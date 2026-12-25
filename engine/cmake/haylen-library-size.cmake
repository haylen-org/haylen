# A library of Windows holds at most 4 GB, so the build of one stops with its name well before that, while there is room to split it.

# Fails when the files `ARGN` together are larger than the library `name` of Windows may become.
function(haylen_check_archive_size name)
  set(limit 3500000000)
  set(total 0)
  foreach(input IN LISTS ARGN)
    file(SIZE "${input}" size)
    math(EXPR total "${total} + ${size}")
  endforeach()
  if(total GREATER limit)
    math(EXPR megabytes "${total} / 1000000")
    message(FATAL_ERROR "The library \"${name}\" would hold ${megabytes} MB, and a library of Windows holds at most 4 GB. Move a part of its sources into a library of their own.")
  endif()
endfunction()

# Checks the size of the objects of a static library of the engine before MSVC archives them.
function(haylen_check_library_size target)
  if(NOT MSVC)
    return()
  endif()
  set(objects "${CMAKE_CURRENT_BINARY_DIR}/library-sizes/${target}-$<CONFIG>.txt")
  file(GENERATE OUTPUT "${objects}" CONTENT "$<JOIN:$<TARGET_OBJECTS:${target}>,\n>\n")
  add_custom_command(TARGET ${target} PRE_LINK
    COMMAND "${CMAKE_COMMAND}" -DLIBRARY=${target} "-DINPUTS=${objects}" -P "${HAYLEN_CMAKE_DIR}/haylen-library-size.cmake"
    VERBATIM
  )
endfunction()

if(CMAKE_SCRIPT_MODE_FILE STREQUAL CMAKE_CURRENT_LIST_FILE)
  file(STRINGS "${INPUTS}" inputs)
  haylen_check_archive_size("${LIBRARY}" ${inputs})
endif()
