# The model tool `haylen-model` prepares the models and textures of apps on the machine that builds them, with the format library of the engine: it prepares the meshes of glTF files for the GPU, converts OpenEXR images into KTX2 textures and bakes the convex hulls of the colliders and the pieces of the breakable nodes of glTF files, and the tests link its library to check it.
# The implementation of V-HACD compiles once, in a library of its own without the warnings of the engine, since its code is the code of a dependency.
add_library(haylen-vhacd STATIC VhacdImplementation.cpp)
target_include_directories(haylen-vhacd SYSTEM PUBLIC "${vhacd_SOURCE_DIR}/include")
find_package(Threads REQUIRED)
target_link_libraries(haylen-vhacd PUBLIC Threads::Threads)
haylen_disable_warnings(haylen-vhacd)

# The bakers and the preparation read glTF files with the reader, the meshes of the 3D renderer and the 3D physics of the engine.
foreach(plugin_option IN ITEMS HAYLEN_PLUGIN_GLTF HAYLEN_PLUGIN_GRAPHICS3D HAYLEN_PLUGIN_PHYSICS3D HAYLEN_PLUGIN_PHYSICS3D_JOLT)
  if(NOT ${plugin_option})
    message(FATAL_ERROR "The model tool bakes glTF files, so it needs \"${plugin_option}\" on. Turn it on, or turn \"HAYLEN_BUILD_TOOLS\" and \"HAYLEN_BUILD_TESTS\" off.")
  endif()
endforeach()

# TinyEXR compiles as C11 from every source of its library, as its own build does, in a library of its own without the warnings of the engine, with its codec of DEFLATE inside it and the Zstandard of the engine, without threads of its own and without its GPU backends, which stay inert.
file(GLOB haylen_tinyexr_sources CONFIGURE_DEPENDS "${tinyexr_SOURCE_DIR}/src/*.c")
add_library(haylen-tinyexr STATIC ${haylen_tinyexr_sources})
set_target_properties(haylen-tinyexr PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)
target_include_directories(haylen-tinyexr SYSTEM PUBLIC "${tinyexr_SOURCE_DIR}/include")
target_include_directories(haylen-tinyexr PRIVATE "${tinyexr_SOURCE_DIR}/src" "${tinyexr_SOURCE_DIR}/deps/math")
target_link_libraries(haylen-tinyexr PRIVATE libzstd_static)
haylen_disable_warnings(haylen-tinyexr)

add_library(haylen-model-tool STATIC
  CollisionBaker.cpp
  ExrConverter.cpp
  FractureBaker.cpp
  GltfFileWriter.cpp
  GltfRepacker.cpp
  KtxFileWriter.cpp
  ModelPreparer.cpp
  ModelTool.cpp
)
target_include_directories(haylen-model-tool PUBLIC "${HAYLEN_ENGINE_DIR}/tools" "${HAYLEN_ENGINE_DIR}/src")
target_link_libraries(haylen-model-tool PUBLIC haylen-tool-common haylen-engine haylen-plugins PRIVATE haylen-vhacd haylen-tinyexr haylen-meshoptimizer libzstd_static)
haylen_enable_warnings(haylen-model-tool)
haylen_enable_coverage(haylen-model-tool)

add_executable(haylen-model ModelToolMain.cpp)
target_link_libraries(haylen-model PRIVATE haylen-model-tool)
set_target_properties(haylen-model PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
haylen_enable_warnings(haylen-model)
