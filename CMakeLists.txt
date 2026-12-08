cmake_minimum_required(VERSION 3.22)

# macOS: universal binary (Apple Silicon + Intel), macOS 11+. Must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")
if(NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Target architectures on macOS")
endif()

project(OpenSvar VERSION 0.3.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(OPENSVAR_BUILD_PLUGIN "Build the JUCE plug-in (AU/VST3/Standalone)" ON)
option(OPENSVAR_BUILD_TESTS  "Build the headless DSP tests" ON)

# ---------------------------------------------------------------------------
# The DSP engine is plain C++ with no dependencies, so it can be tested anywhere.
add_library(opensvar_dsp STATIC
    src/dsp/AcousticMelody.cpp
    src/dsp/Engine.cpp
    src/dsp/Drum.cpp
    src/dsp/Taal.cpp)
target_include_directories(opensvar_dsp PUBLIC src)
include(cmake/EmbedRhythm.cmake)
opensvar_embed_pcm(opensvar_dsp melody "${CMAKE_CURRENT_SOURCE_DIR}/assets/acoustic/melodic")
set_target_properties(opensvar_dsp PROPERTIES POSITION_INDEPENDENT_CODE ON)

if(OPENSVAR_BUILD_TESTS)
    enable_testing()
    add_executable(opensvar_tests tests/EngineTests.cpp)
    target_link_libraries(opensvar_tests PRIVATE opensvar_dsp)
    add_test(NAME engine COMMAND opensvar_tests)
    add_executable(opensvar_acoustic_rhythm_tests tests/AcousticRhythmTests.cpp)
    target_link_libraries(opensvar_acoustic_rhythm_tests PRIVATE opensvar_dsp)
    add_test(NAME acoustic_rhythm COMMAND opensvar_acoustic_rhythm_tests)
endif()

if(NOT OPENSVAR_BUILD_PLUGIN)
    return()
endif()

# ---------------------------------------------------------------------------
# JUCE: use a local checkout if JUCE_DIR is given, otherwise download it.
set(JUCE_DIR "" CACHE PATH "Path to a local JUCE checkout (optional)")
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.6
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(OPENSVAR_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND OPENSVAR_FORMATS AU)
endif()

juce_add_plugin(OpenSvar
    COMPANY_NAME "OpenSvar"
    COMPANY_WEBSITE "https://github.com/MrNotMarried/Indianinstruments-"
    BUNDLE_ID "org.opensvar.opensvar"
    PLUGIN_MANUFACTURER_CODE Osvr
    PLUGIN_CODE Svar
    PRODUCT_NAME "OpenSvar"
    DESCRIPTION "Open-source Indian instruments"
    FORMATS ${OPENSVAR_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    VST3_CATEGORIES Instrument Synth
    MICROPHONE_PERMISSION_ENABLED FALSE)

set(credit_sources assets/acoustic/rhythm/CREDITS.md assets/acoustic/melodic/CREDITS.md)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${credit_sources})
foreach(credit_file IN LISTS credit_sources)
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/${credit_file}" credit_text)
    string(APPEND SAMPLE_CREDITS "${credit_text}\n\n")
endforeach()
configure_file(cmake/SampleCredits.h.in generated/SampleCredits.h @ONLY)
target_include_directories(OpenSvar PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

target_sources(OpenSvar PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp)

target_compile_definitions(OpenSvar PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(OpenSvar
    PRIVATE
        opensvar_dsp
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Optional: a tiny VST3 host that loads the built plug-in and stress-tests it.
option(OPENSVAR_BUILD_HOST_TEST "Build the VST3 hosting test" OFF)
if(OPENSVAR_BUILD_HOST_TEST)
    juce_add_console_app(opensvar_host_test PRODUCT_NAME "opensvar_host_test")
    target_sources(opensvar_host_test PRIVATE tests/HostTest.cpp)
    target_compile_definitions(opensvar_host_test PRIVATE
        JUCE_PLUGINHOST_VST3=1
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0)
    target_link_libraries(opensvar_host_test PRIVATE
        juce::juce_audio_processors
        juce::juce_audio_utils
        juce::juce_recommended_config_flags)
    add_dependencies(opensvar_host_test OpenSvar_VST3)
endif()
