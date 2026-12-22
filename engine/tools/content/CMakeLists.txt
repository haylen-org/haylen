# The content tool `haylen-content` builds, verifies, inspects, compares and publishes the protected releases of apps on the machine that builds them, with the format library of the engine, and writes the shader packages of 3D of apps from those of the SDK, and the tests link its library to check it.
# The content tool writes the shader packages of apps by the features of the 3D renderer.
if(NOT HAYLEN_PLUGIN_GRAPHICS3D)
  message(FATAL_ERROR "The content tool writes the shader packages of 3D, so it needs \"HAYLEN_PLUGIN_GRAPHICS3D\" on. Turn it on, or turn \"HAYLEN_BUILD_TOOLS\" and \"HAYLEN_BUILD_TESTS\" off.")
endif()

add_library(haylen-content-tool STATIC
  BootstrapWriter.cpp
  ChannelPublisher.cpp
  ContentTool.cpp
  KeyStore.cpp
  ReleaseInspector.cpp
  ReleaseStager.cpp
  SecureRandom.cpp
  ShaderStripper.cpp
)
target_include_directories(haylen-content-tool PUBLIC "${HAYLEN_ENGINE_DIR}/tools" "${HAYLEN_ENGINE_DIR}/src" "${HAYLEN_ENGINE_DIR}/lua/src")
target_link_libraries(haylen-content-tool PUBLIC haylen-content-writer haylen-lua haylen-plugins haylen-monocypher haylen-tool-common PRIVATE libzstd_static)
if(WIN32)
  target_link_libraries(haylen-content-tool PRIVATE advapi32 bcrypt)
endif()
haylen_enable_warnings(haylen-content-tool)
haylen_enable_coverage(haylen-content-tool)

add_executable(haylen-content ContentToolMain.cpp)
# The tool reads the configuration of apps with the engine, whose graphics calls the null GPU device of the headless runtime completes, with every optional plugin of the build.
target_link_libraries(haylen-content PRIVATE haylen-content-tool haylen-built-in-plugins haylen-built-in-modules haylen-headless-runtime)
set_target_properties(haylen-content PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
haylen_enable_warnings(haylen-content)
