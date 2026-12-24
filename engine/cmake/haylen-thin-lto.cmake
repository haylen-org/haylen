# Gives the options that lld takes for a link of thin LTO, which are none where another linker makes the program. The link takes every processor and keeps the machine code of each module in the folder `lto` of the build tree, so the next link of the program, or of another one of the tree, compiles only what changed. An entry of the cache is named after the hash of everything that its code comes from, so the program is the same with and without the cache, and the policy bounds the size of the folder after every link.
function(haylen_thin_lto_options out)
  if(MSVC OR APPLE)
    set(${out} "" PARENT_SCOPE)
    return()
  endif()
  set(${out} "LINKER:--thinlto-jobs=all" "LINKER:--thinlto-cache-dir=${CMAKE_BINARY_DIR}/lto" "LINKER:--thinlto-cache-policy=cache_size_bytes=4g:prune_interval=0s" PARENT_SCOPE)
endfunction()
