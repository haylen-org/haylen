# The content tool `haylen-content` builds, verifies, inspects, compares and publishes the protected releases of apps on the machine that builds them, with the format library of the engine, writes the shader packages of 3D of apps from those of the SDK and bakes the convex hulls of the colliders and the pieces of the breakable nodes of their glTF files, and the tests link its library to check it.
# The implementation of V-HACD compiles once, in a library of its own without the warnings of the engine, since its code is the code of a dependency.
add_library(haylen-vhacd STATIC VhacdImplementation.cpp)
target_include_directories(haylen-vhacd SYSTEM PUBLIC "${vhacd_SOURCE_DIR}/include")
find_package(Threads REQUIRED)
target_link_libraries(haylen-vhacd PUBLIC Threads::Threads)
haylen_disable_warnings(haylen-vhacd)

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
target_link_libraries(haylen-content-tool PUBLIC haylen-content-writer haylen-lua haylen-monocypher PRIVATE haylen-vhacd)
if(WIN32)
  target_link_libraries(haylen-content-tool PRIVATE advapi32 bcrypt)
endif()
haylen_enable_warnings(haylen-content-tool)
haylen_enable_coverage(haylen-content-tool)

add_executable(haylen-content ContentToolMain.cpp)
# The tool reads the configuration of apps with the engine, whose graphics calls the null GPU device of the headless runtime completes.
target_link_libraries(haylen-content PRIVATE haylen-content-tool haylen-headless-runtime)
set_target_properties(haylen-content PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
haylen_enable_warnings(haylen-content)
