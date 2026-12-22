# The library of what every host tool of the engine shares: the reading of its command line and the sentence of a failure.
add_library(haylen-tool-common STATIC CommandLine.cpp)
target_include_directories(haylen-tool-common PUBLIC "${HAYLEN_ENGINE_DIR}/tools")
target_link_libraries(haylen-tool-common PUBLIC haylen-engine)
haylen_enable_warnings(haylen-tool-common)
haylen_enable_coverage(haylen-tool-common)
