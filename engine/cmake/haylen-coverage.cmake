function(haylen_enable_coverage target)
  if(NOT HAYLEN_ENABLE_COVERAGE)
    return()
  endif()

  if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "Coverage uses LLVM source-based coverage and requires Clang.")
  endif()

  # Every instrumented program writes its profile into the build tree, including the test discovery that runs after linking. The coverage mapping names the files of the engine as `engine/...` through the maps of `haylen-release.cmake`, relative to a compilation folder of `.`, so the report that the tooling writes from the root of the repository finds them.
  set(profile "-fprofile-instr-generate=${CMAKE_BINARY_DIR}/coverage/haylen-%p.profraw")
  target_compile_options(${target} PRIVATE "${profile}" -fcoverage-mapping -fcoverage-compilation-dir=.)
  target_link_options(${target} PRIVATE "${profile}")
endfunction()
