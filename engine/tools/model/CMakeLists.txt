# The model tool `haylen-model` prepares the models and textures of apps on the machine that builds them, with the format library of the engine: it prepares the meshes of glTF files for the GPU, encodes images into KTX2 textures, combines the meshes of their nodes, bakes the convex hulls of their colliders, the pieces of their breakable nodes and the impostors of their models, bakes the light of their scenes into lightmaps and probes, bakes the ground of their scenes into navigation meshes and bakes their clips into vertex animations. The tests link its library to check it.

# The implementation of V-HACD compiles once, in a library of its own without the warnings of the engine, since its code is the code of a dependency.
add_library(haylen-vhacd STATIC VhacdImplementation.cpp)
target_include_directories(haylen-vhacd SYSTEM PUBLIC "${vhacd_SOURCE_DIR}/include")
find_package(Threads REQUIRED)
target_link_libraries(haylen-vhacd PUBLIC Threads::Threads)
haylen_disable_warnings(haylen-vhacd)
haylen_license_targets(v-hacd haylen-vhacd)

# The bakers and the preparation read glTF files with the reader, the meshes of the 3D renderer, the 3D physics, the 3D navigation and the booleans of meshes of the engine.
foreach(plugin_option IN ITEMS HAYLEN_PLUGIN_GLTF HAYLEN_PLUGIN_GRAPHICS3D HAYLEN_PLUGIN_NAVIGATION3D HAYLEN_PLUGIN_NAVIGATION3D_RECAST HAYLEN_PLUGIN_PHYSICS3D HAYLEN_PLUGIN_PHYSICS3D_JOLT HAYLEN_PLUGIN_PROCEDURAL3D HAYLEN_PLUGIN_PROCEDURAL3D_MANIFOLD)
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
haylen_license_targets(tinyexr haylen-tinyexr)

# The encoder of Basis Universal compiles in a library of its own without the warnings of the engine, on the transcoder and the Zstandard of the engine, without its readers of image files, OpenCL and the decoder of ASTC that it brings for its own checks, with its kernels of SSE4.1 on x64, whose instructions every x64 build of the engine compiles with.
set(haylen_basis_encoder_sources basisu_astc_hdr_6x6_enc basisu_astc_hdr_common basisu_astc_ldr_common basisu_astc_ldr_encode basisu_astc_ldr_fencode basisu_backend basisu_basis_file basisu_bc15_spmd basisu_bc15_spmd_sse basisu_bc7e_scalar basisu_bc7enc basisu_comp basisu_dds_export basisu_enc basisu_etc basisu_frontend basisu_gpu_texture basisu_kernels_sse basisu_opencl basisu_pvrtc1_4 basisu_resample_filters basisu_resampler basisu_ssim basisu_uastc_enc basisu_uastc_hdr_4x4_enc basisu_xbc7_encode)
list(TRANSFORM haylen_basis_encoder_sources PREPEND "${basis_universal_SOURCE_DIR}/encoder/")
list(TRANSFORM haylen_basis_encoder_sources APPEND ".cpp")
add_library(haylen-basis-encoder STATIC ${haylen_basis_encoder_sources})
target_include_directories(haylen-basis-encoder SYSTEM PUBLIC "${basis_universal_SOURCE_DIR}/encoder")
target_link_libraries(haylen-basis-encoder PUBLIC haylen-basis-transcoder Threads::Threads PRIVATE libzstd_static)
set(haylen_basis_encoder_sse 0)
if(HAYLEN_X64_INSTRUCTIONS OR (MSVC AND CMAKE_CXX_COMPILER_ARCHITECTURE_ID MATCHES "^(x64|X64)$"))
  set(haylen_basis_encoder_sse 1)
endif()
target_compile_definitions(haylen-basis-encoder PUBLIC BASISU_USE_WUFFS_LDR_LOADER=0 BASISU_SUPPORT_OPENCL=0 BASISU_SUPPORT_SSE=${haylen_basis_encoder_sse})
haylen_disable_warnings(haylen-basis-encoder)
haylen_license_targets(basis-universal haylen-basis-encoder)

# The encoder of ASTC compiles its core in a library of its own without the warnings of the engine, without its command line, with the instructions of x86-64-v2 on x64 and of NEON on arm64, which every build of the engine runs on, named for each architecture, since MSVC defines no macro that tells SSE4.2 and POPCNT.
file(GLOB haylen_astc_encoder_sources CONFIGURE_DEPENDS "${astc_encoder_SOURCE_DIR}/Source/astcenc_*.cpp")
add_library(haylen-astc-encoder STATIC ${haylen_astc_encoder_sources})
target_include_directories(haylen-astc-encoder SYSTEM PUBLIC "${astc_encoder_SOURCE_DIR}/Source")
set(haylen_astc_encoder_instructions ASTCENC_SSE=0 ASTCENC_POPCNT=0 ASTCENC_NEON=0)
if(haylen_basis_encoder_sse)
  set(haylen_astc_encoder_instructions ASTCENC_SSE=42 ASTCENC_POPCNT=1 ASTCENC_NEON=0)
elseif(CMAKE_OSX_ARCHITECTURES STREQUAL "arm64" OR (NOT CMAKE_OSX_ARCHITECTURES AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(arm64|aarch64|ARM64)$"))
  set(haylen_astc_encoder_instructions ASTCENC_SSE=0 ASTCENC_POPCNT=0 ASTCENC_NEON=1)
endif()
target_compile_definitions(haylen-astc-encoder PRIVATE ${haylen_astc_encoder_instructions} ASTCENC_AVX=0 ASTCENC_F16C=0 ASTCENC_SVE=0)
haylen_disable_warnings(haylen-astc-encoder)
haylen_license_targets(astc-encoder haylen-astc-encoder)

add_library(haylen-model-tool STATIC
  AccessorWriter.cpp
  AstcEncoder.cpp
  BakeScene.cpp
  BakedSky.cpp
  BasisEncoder.cpp
  BcEncoder.cpp
  BooleanBaker.cpp
  ClipPreparer.cpp
  CollisionBaker.cpp
  EncoderThreads.cpp
  ExrConverter.cpp
  FractureBaker.cpp
  GltfFileWriter.cpp
  GltfRepacker.cpp
  IconDrawer.cpp
  ImagePreparer.cpp
  ImpostorBaker.cpp
  ImpostorFile.cpp
  ImpostorRasterizer.cpp
  LevelAppender.cpp
  LevelBuilder.cpp
  LevelPreview.cpp
  LightSampling.cpp
  LightTracer.cpp
  LightmapBaker.cpp
  LightmapCoordinates.cpp
  LightmapCopies.cpp
  LightmapFile.cpp
  LightmapPages.cpp
  MaterialShaderWriter.cpp
  MeshRepacker.cpp
  ModelMetadata.cpp
  ModelPreparer.cpp
  ModelSurfaces.cpp
  ModelTool.cpp
  NavMeshBaker.cpp
  OutputFile.cpp
  PointPreparer.cpp
  ProbeBaker.cpp
  ProbeRooms.cpp
  ProceduralFunctions.cpp
  ProceduralGraphWriter.cpp
  SampleSequence.cpp
  ShaderGraphBuilder.cpp
  ShadowChannels.cpp
  SkinPoses.cpp
  StillNodes.cpp
  TextureEncoder.cpp
  TextureLevels.cpp
  VertexAnimationBaker.cpp
)
target_include_directories(haylen-model-tool PUBLIC "${HAYLEN_ENGINE_DIR}/tools" "${HAYLEN_ENGINE_DIR}/src")
target_link_libraries(haylen-model-tool PUBLIC haylen-tool-common haylen-engine haylen-plugins PRIVATE haylen-vhacd haylen-tinyexr haylen-basis-encoder haylen-astc-encoder haylen-meshoptimizer libzstd_static Threads::Threads)
haylen_enable_warnings(haylen-model-tool)
haylen_enable_coverage(haylen-model-tool)

add_executable(haylen-model ModelToolMain.cpp)
target_link_libraries(haylen-model PRIVATE haylen-model-tool)
set_target_properties(haylen-model PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
haylen_enable_warnings(haylen-model)
