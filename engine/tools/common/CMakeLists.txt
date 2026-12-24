# The library of what every host tool of the engine shares: the reading of its command line and the sentence of a failure.
add_library(haylen-tool-common STATIC CommandLine.cpp)
target_include_directories(haylen-tool-common PUBLIC "${HAYLEN_ENGINE_DIR}/tools")
target_link_libraries(haylen-tool-common PUBLIC haylen-engine)
# Windows hands a program its command line in the code page of the process, so every tool embeds the application manifest of the engine, whose code page is UTF-8, and takes a path in any language.
if(WIN32)
  target_sources(haylen-tool-common INTERFACE "${HAYLEN_ENGINE_DIR}/platform/windows/haylen.manifest")
endif()
haylen_enable_warnings(haylen-tool-common)
haylen_enable_coverage(haylen-tool-common)
