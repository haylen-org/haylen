# The content tool `haylen-content` builds, verifies, inspects, compares and publishes the protected releases of apps on the machine that builds them, with the format library of the engine, writes the shader packages of 3D of apps from those of the SDK and bakes the convex hulls of the colliders and the pieces of the breakable nodes of their glTF files, and the tests link its library to check it.
# The implementation of V-HACD compiles once, in a library of its own without the warnings of the engine, since its code is the code of a dependency.
add_library(haylen-vhacd STATIC VhacdImplementation.cpp)
target_include_directories(haylen-vhacd SYSTEM PUBLIC "${vhacd_SOURCE_DIR}/include")
find_package(Threads REQUIRED)
target_link_libraries(haylen-vhacd PUBLIC Threads::Threads)
haylen_disable_warnings(haylen-vhacd)

# The bakers read glTF files with the reader and the 3D physics of the engine, and the shader packages of apps follow the features of the 3D renderer.
foreach(plugin_option IN ITEMS HAYLEN_PLUGIN_GLTF HAYLEN_PLUGIN_GRAPHICS3D HAYLEN_PLUGIN_PHYSICS3D HAYLEN_PLUGIN_PHYSICS3D_JOLT)
  if(NOT ${plugin_option})
    message(FATAL_ERROR "The content tool bakes glTF files and writes the shader packages of 3D, so it needs \"${plugin_option}\" on. Turn it on, or turn \"HAYLEN_BUILD_TOOLS\" and \"HAYLEN_BUILD_TESTS\" off.")
  endif()
endforeach()

add_library(haylen-content-tool STATIC
  BootstrapWriter.cpp
  ChannelPublisher.cpp
  CollisionBaker.cpp
  ContentTool.cpp
  FractureBaker.cpp
  GltfFileWriter.cpp
  KeyStore.cpp
  ReleaseInspector.cpp
  ReleaseStager.cpp
  SecureRandom.cpp
  ShaderStripper.cpp
)
target_include_directories(haylen-content-tool PUBLIC "${HAYLEN_ENGINE_DIR}/tools" "${HAYLEN_ENGINE_DIR}/src" "${HAYLEN_ENGINE_DIR}/lua/src")
target_link_libraries(haylen-content-tool PUBLIC haylen-content-writer haylen-lua haylen-plugins haylen-monocypher PRIVATE haylen-vhacd)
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
