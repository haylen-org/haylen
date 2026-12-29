# Asks the program `PROGRAM` of GoogleTest for its suites and writes a test of CTest for each one into the file `SUITES`, as the build of the program does.

# The seconds that a suite takes at most, far above the slowest one of the slowest machine with a sanitizer, so a test that hangs fails its suite alone and the others still run.
set(limit 900)

execute_process(COMMAND "${PROGRAM}" --gtest_list_tests OUTPUT_VARIABLE listed COMMAND_ERROR_IS_FATAL ANY TIMEOUT 60)
# GoogleTest names a suite at the start of a line with a dot at its end, and its tests in the lines below, which start with spaces.
string(REGEX MATCHALL "(^|\n)[^ .\r\n]+\\.[ \r\n]" names "${listed}")
set(tests "")
foreach(name IN LISTS names)
  string(REGEX REPLACE "[ .\r\n]" "" suite "${name}")
  string(APPEND tests "add_test([[${suite}]] [[${PROGRAM}]] [[--gtest_filter=${suite}.*]])\nset_tests_properties([[${suite}]] PROPERTIES TIMEOUT ${limit})\n")
endforeach()
if(NOT tests)
  message(FATAL_ERROR "The program \"${PROGRAM}\" lists no test.")
endif()
file(WRITE "${SUITES}" "${tests}")
