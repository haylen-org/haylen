# The content tool `haylen-content` builds, verifies, inspects, compares and publishes the protected releases of apps on the machine that builds them, with the format library of the engine, and writes the shader packages of 3D of apps from those of the SDK, and the tests link its libraries to check it.
if(NOT HAYLEN_PLUGIN_GRAPHICS3D)
  message(FATAL_ERROR "The content tool writes the shader packages of 3D, so it needs \"HAYLEN_PLUGIN_GRAPHICS3D\" on. Turn it on, or turn \"HAYLEN_BUILD_TOOLS\" and \"HAYLEN_BUILD_TESTS\" off.")
endif()

# The parts of the tool, which take the modules of the scripts compiled by the `content::ModuleCompiler` that they receive, so the tests of the core link them without Lua.
add_library(haylen-content-releases STATIC
  BootstrapWriter.cpp
  ChannelPublisher.cpp
  KeyStore.cpp
  ReleaseInspector.cpp
  ReleaseStager.cpp
  SecureRandom.cpp
  ShaderStripper.cpp
)
target_include_directories(haylen-content-releases PUBLIC "${HAYLEN_ENGINE_DIR}/tools" "${HAYLEN_ENGINE_DIR}/src")
target_link_libraries(haylen-content-releases PUBLIC haylen-content-writer haylen-plugins haylen-tool-common PRIVATE libzstd_static)
if(WIN32)
  target_link_libraries(haylen-content-releases PRIVATE advapi32 bcrypt)
endif()
haylen_enable_warnings(haylen-content-releases)
haylen_enable_coverage(haylen-content-releases)

# The command line of the tool, which compiles the Lua modules of apps into bytecode with the Lua of the engine.
add_library(haylen-content-tool STATIC ContentTool.cpp)
target_include_directories(haylen-content-tool PUBLIC "${HAYLEN_ENGINE_DIR}/lua/src")
target_link_libraries(haylen-content-tool PUBLIC haylen-content-releases haylen-lua)
haylen_enable_warnings(haylen-content-tool)
haylen_enable_coverage(haylen-content-tool)

add_executable(haylen-content ContentToolMain.cpp)
# The tool reads the configuration of apps with the engine, whose graphics calls the null GPU device of the headless runtime completes, with every optional plugin of the build.
target_link_libraries(haylen-content PRIVATE haylen-content-tool haylen-built-in-plugins haylen-built-in-modules haylen-headless-runtime)
set_target_properties(haylen-content PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
haylen_enable_warnings(haylen-content)
