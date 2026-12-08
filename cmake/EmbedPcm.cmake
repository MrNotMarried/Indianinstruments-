include_guard(GLOBAL)
find_package(Python3 COMPONENTS Interpreter REQUIRED)

function(opensvar_embed_pcm target bank folder)
    file(GLOB_RECURSE wavs CONFIGURE_DEPENDS "${folder}/*.wav")
    file(GLOB metadata CONFIGURE_DEPENDS "${folder}/roots.tsv")
    set(generator "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../tools/embed_pcm.py")
    set(output "${CMAKE_CURRENT_BINARY_DIR}/${bank}_pcm.cpp")
    set(inputs "${CMAKE_CURRENT_BINARY_DIR}/${bank}_pcm_inputs.txt")
    file(GENERATE OUTPUT "${inputs}" CONTENT "${wavs};${metadata}")
    add_custom_command(OUTPUT "${output}"
        COMMAND "${Python3_EXECUTABLE}" "${generator}" "${bank}" "${folder}" "${output}"
        DEPENDS "${generator}" "${inputs}" ${wavs} ${metadata}
        COMMENT "Embedding ${bank} recordings"
        VERBATIM)
    target_sources(${target} PRIVATE "${output}")
endfunction()
