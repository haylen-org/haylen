# Embeds a binary file into a target as the static method named by the `symbol` argument of `haylen::core::EmbeddedFiles`, which the header `engine/src/core/EmbeddedFiles.hpp` declares. The command reads only the files it names, so it waits for no library that the target links, and one source that fails to compile keeps no source of another target from compiling and showing its own warnings.
function(haylen_embed_file target file symbol)
  set(output "${CMAKE_CURRENT_BINARY_DIR}/generated/embedded/${symbol}.cpp")
  add_custom_command(
    OUTPUT "${output}"
    COMMAND "${CMAKE_COMMAND}" -D "INPUT=${file}" -D "OUTPUT=${output}" -D "SYMBOL=${symbol}" -P "${HAYLEN_CMAKE_DIR}/haylen-embed-generate.cmake"
    DEPENDS "${file}" "${HAYLEN_CMAKE_DIR}/haylen-embed-generate.cmake"
    COMMENT "Embedding \"${file}\""
    VERBATIM
    DEPENDS_EXPLICIT_ONLY
  )
  target_sources(${target} PRIVATE "${output}")
endfunction()
