include("${CMAKE_CURRENT_LIST_DIR}/EmbedPcm.cmake")
opensvar_embed_pcm(opensvar_dsp rhythm "${CMAKE_CURRENT_SOURCE_DIR}/assets/acoustic/rhythm")
target_sources(opensvar_dsp PRIVATE src/dsp/AcousticRhythm.cpp)
