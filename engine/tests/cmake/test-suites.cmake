# Registers every suite of a program of GoogleTest with CTest under the name of the suite, one process for each suite, since most tests take less time than their program takes to start. The build of the program asks it for its suites and writes them into a file beside the list of the tests of the folder, which CTest reads.
function(haylen_add_test_suites target)
  set(suites "${CMAKE_CURRENT_BINARY_DIR}/${target}-suites.cmake")
  add_custom_command(TARGET ${target} POST_BUILD
    COMMAND "${CMAKE_COMMAND}" "-DPROGRAM=$<TARGET_FILE:${target}>" "-DSUITES=${suites}" -P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/list-suites.cmake"
    BYPRODUCTS "${suites}"
    COMMENT "Listing the suites of ${target}"
    VERBATIM
  )

  # A tree whose program was never built has no suites to run, which CTest reports as a failed test instead of passing without them.
  set(include "${CMAKE_CURRENT_BINARY_DIR}/${target}-include.cmake")
  file(CONFIGURE OUTPUT "${include}" CONTENT [=[
if(EXISTS "@suites@")
  include("@suites@")
else()
  add_test("@target@-is-not-built" "@target@-is-not-built")
endif()
]=] @ONLY)
  set_property(DIRECTORY APPEND PROPERTY TEST_INCLUDE_FILES "${include}")
endfunction()
