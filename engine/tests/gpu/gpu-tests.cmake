# The GPU tests run the conformance suite of the GPU devices and the reference scenes of the 2D and 3D renderers on every device the build compiled, or on the one that `HAYLEN_TEST_GRAPHICS_API` names, with what the devices add to `HAYLEN_GPU_TEST_SOURCES`, `HAYLEN_GPU_TEST_LIBRARIES` and the offscreen contexts of `HAYLEN_GPU_OFFSCREEN_SOURCES` and `HAYLEN_GPU_OFFSCREEN_LIBRARIES`. They need a GPU, so CTest leaves them to `haylen engine test --gpu`. They also run the tests of the determinism of 2D and 3D physics and of what feeds their steps, so every platform they run on, the web and Android among them, checks their hashes.
haylen_require_every_plugin("The GPU tests")
set(haylen_tests_dir "${HAYLEN_ENGINE_DIR}/tests")
set(haylen_gpu_test_sources
  "${haylen_tests_dir}/2d/physics/DeterminismTests.cpp"
  "${haylen_tests_dir}/3d/physics/DeterminismTests.cpp"
  "${haylen_tests_dir}/core/StepHashesTests.cpp"
  "${haylen_tests_dir}/gpu/BlendTests.cpp"
  "${haylen_tests_dir}/gpu/Brdf3DTests.cpp"
  "${haylen_tests_dir}/gpu/BufferReadTests.cpp"
  "${haylen_tests_dir}/gpu/BufferTests.cpp"
  "${haylen_tests_dir}/gpu/Cloth3DTests.cpp"
  "${haylen_tests_dir}/gpu/ChartImageTests.cpp"
  "${haylen_tests_dir}/gpu/ComputeTests.cpp"
  "${haylen_tests_dir}/gpu/ContractDevice3DTests.cpp"
  "${haylen_tests_dir}/gpu/ContractPictures3DTests.cpp"
  "${haylen_tests_dir}/gpu/ContractScenes3DTests.cpp"
  "${haylen_tests_dir}/gpu/ContractTexturesTests.cpp"
  "${haylen_tests_dir}/gpu/ContractViewEffects3DTests.cpp"
  "${haylen_tests_dir}/gpu/DebugDrawing3DTests.cpp"
  "${haylen_tests_dir}/gpu/DepthStencilTests.cpp"
  "${haylen_tests_dir}/gpu/DrawTests.cpp"
  "${haylen_tests_dir}/gpu/DriverIssuesTests.cpp"
  "${haylen_tests_dir}/gpu/EmbeddedReplayTests.cpp"
  "${haylen_tests_dir}/gpu/ExternalImageTests.cpp"
  "${haylen_tests_dir}/gpu/FloatingSurfacesTests.cpp"
  "${haylen_tests_dir}/gpu/Fluid3DTests.cpp"
  "${haylen_tests_dir}/gpu/GpuAlgorithmsTests.cpp"
  "${haylen_tests_dir}/gpu/LifetimeTests.cpp"
  "${haylen_tests_dir}/gpu/LightmapBake3DTests.cpp"
  "${haylen_tests_dir}/gpu/LightProbeGrid3DTests.cpp"
  "${haylen_tests_dir}/gpu/Material3DTests.cpp"
  "${haylen_tests_dir}/gpu/MemoryTrimTests.cpp"
  "${haylen_tests_dir}/gpu/MetaballMesh3DTests.cpp"
  "${haylen_tests_dir}/gpu/ModelAtlas3DTests.cpp"
  "${haylen_tests_dir}/gpu/NativeScopeTests.cpp"
  "${haylen_tests_dir}/gpu/NativeSurfaceTests.cpp"
  "${haylen_tests_dir}/gpu/PassTests.cpp"
  "${haylen_tests_dir}/gpu/PathTracer3DTests.cpp"
  "${haylen_tests_dir}/gpu/PipelineCacheTests.cpp"
  "${haylen_tests_dir}/gpu/Renderer2DImageTests.cpp"
  "${haylen_tests_dir}/gpu/Renderer3DImageTests.cpp"
  "${haylen_tests_dir}/gpu/Renderer3DReferenceTests.cpp"
  "${haylen_tests_dir}/gpu/ShaderPackageTests.cpp"
  "${haylen_tests_dir}/gpu/SurfaceTests.cpp"
  "${haylen_tests_dir}/gpu/TextureCompressionTests.cpp"
  "${haylen_tests_dir}/gpu/TextureDisplayTests.cpp"
  "${haylen_tests_dir}/gpu/TextureReadTests.cpp"
  "${haylen_tests_dir}/gpu/TextureSimulationTests.cpp"
  "${haylen_tests_dir}/gpu/TextureTests.cpp"
  "${haylen_tests_dir}/gpu/TraceScene3DTests.cpp"
  "${haylen_tests_dir}/gpu/XrSessionTests.cpp"
  "${haylen_tests_dir}/data/contract/c-plugin/HazePlugin.c"
  "${haylen_tests_dir}/data/contract/c-plugin/PicturesPlugin.c"
  "${haylen_tests_dir}/data/contract/c-plugin/ScenePlugin.c"
  "${haylen_tests_dir}/data/contract/c-plugin/ShadePlugin.c"
  "${haylen_tests_dir}/data/contract/c-plugin/TallyPlugin.c"
  "${haylen_tests_dir}/gpu/support/CompressedBlocks.cpp"
  "${haylen_tests_dir}/gpu/support/GpuFixture.cpp"
  "${haylen_tests_dir}/gpu/support/GraphicsFixture.cpp"
  "${haylen_tests_dir}/gpu/support/ImageOwner.cpp"
  "${haylen_tests_dir}/gpu/support/ImageComparison.cpp"
  "${haylen_tests_dir}/gpu/support/LoggedErrors.cpp"
  "${haylen_tests_dir}/gpu/support/MotionProbe.cpp"
  "${haylen_tests_dir}/gpu/support/NativeCommands.cpp"
  "${haylen_tests_dir}/gpu/support/OffscreenSurface.cpp"
  "${haylen_tests_dir}/gpu/support/Renderer3DFixture.cpp"
  "${haylen_tests_dir}/gpu/support/ViewCapture3D.cpp"
  "${haylen_tests_dir}/support/AllocationTracker.cpp"
  "${haylen_tests_dir}/support/BehaviorGraphBuilder.cpp"
  "${haylen_tests_dir}/support/EngineFixture.cpp"
  "${haylen_tests_dir}/support/Environment.cpp"
  "${haylen_tests_dir}/support/EventLoop.cpp"
  "${haylen_tests_dir}/support/FeatureViews3D.cpp"
  "${haylen_tests_dir}/support/NavMeshBackends2D.cpp"
  "${haylen_tests_dir}/support/NavMeshBackends3D.cpp"
  "${haylen_tests_dir}/support/TemporaryDirectory.cpp"
  "${haylen_tests_dir}/support/TestDevice.cpp"
  "${haylen_tests_dir}/support/RecordedEvent.cpp"
  "${haylen_tests_dir}/support/TestFiles.cpp"
  "${haylen_tests_dir}/support/UiFixture.cpp"
  ${HAYLEN_GPU_TEST_SOURCES}
  ${HAYLEN_GPU_OFFSCREEN_SOURCES}
)
# Android starts the tests as an app, whose NativeActivity loads them as a library, since a program that adb starts reaches the Vulkan driver of some devices only from an app.
if(ANDROID)
  add_library(haylen-gpu-tests SHARED ${haylen_gpu_test_sources})
else()
  add_executable(haylen-gpu-tests ${haylen_gpu_test_sources})
endif()
# The scenes of the tests play with every optional plugin of the build, such as the 3D renderer and the physics whose determinism they check.
target_link_libraries(haylen-gpu-tests PRIVATE haylen::engine haylen-built-in-plugins haylen::headless haylen::gpu haylen-harfbuzz ${HAYLEN_GPU_TEST_LIBRARIES} ${HAYLEN_GPU_OFFSCREEN_LIBRARIES})
target_include_directories(haylen-gpu-tests PRIVATE "${haylen_tests_dir}" "${haylen_tests_dir}/data/contract/c-plugin" "${HAYLEN_ENGINE_DIR}/src")
set_target_properties(haylen-gpu-tests PROPERTIES C_STANDARD 11 C_STANDARD_REQUIRED ON C_EXTENSIONS OFF)

# The surfaces beyond the window are a `CAMetalLayer` on Apple platforms, a hidden window on Windows, a window of X11 on Linux, whose display server the tests reach when one runs, and a canvas of the page on the web.
if(APPLE)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/apple/SecondSurface.mm")
  set_source_files_properties("${haylen_tests_dir}/gpu/support/apple/SecondSurface.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(haylen-gpu-tests PRIVATE "-framework QuartzCore")
else()
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/SecondSurface.cpp")
endif()
# The buffers of the platform that the tests hand the devices as frames are pixel buffers over an IOSurface on Apple platforms, hardware buffers on Android, shared textures of Direct3D 11 on Windows and DMA-BUFs that Vulkan exports on Linux.
if(APPLE)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/apple/PlatformBuffer.mm")
  set_source_files_properties("${haylen_tests_dir}/gpu/support/apple/PlatformBuffer.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(haylen-gpu-tests PRIVATE "-framework CoreVideo")
elseif(ANDROID)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/android/PlatformBuffer.cpp")
elseif(WIN32)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/windows/PlatformBuffer.cpp")
  target_link_libraries(haylen-gpu-tests PRIVATE d3d11 dxgi)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND "vulkan" IN_LIST HAYLEN_GRAPHICS_APIS)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/linux/PlatformBuffer.cpp")
else()
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/PlatformBuffer.cpp")
endif()
# The tests of Windows load the software adapter of Direct3D that the tooling pins, and no other system has one to load.
if(WIN32)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/windows/SoftwareAdapter.cpp")
else()
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/SoftwareAdapter.cpp")
endif()
# The surfaces whose presented images the tests read back are the window of an image reader on Android and a `CAMetalLayer` that keeps its drawables on Apple platforms.
if(APPLE)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/apple/ReadableSurface.mm")
  set_source_files_properties("${haylen_tests_dir}/gpu/support/apple/ReadableSurface.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
elseif(ANDROID)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/android/ImageWindow.cpp" "${haylen_tests_dir}/gpu/support/android/ReadableSurface.cpp")
  target_link_libraries(haylen-gpu-tests PRIVATE mediandk nativewindow)
else()
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/ReadableSurface.cpp")
endif()
# The Metal device loads the programs of the renderer from the libraries that the build precompiled and compiles the other sources in the compiler service of Metal.
if("metal" IN_LIST HAYLEN_GRAPHICS_APIS)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/metal/CommandFailureTests.mm" "${haylen_tests_dir}/gpu/metal/MetalLibrariesTests.mm" "${haylen_tests_dir}/gpu/metal/BackgroundCompilesTests.mm" "${haylen_tests_dir}/gpu/metal/ProgramFunctionsTests.mm" "${haylen_tests_dir}/gpu/metal/LibraryCacheTests.mm" "${haylen_tests_dir}/gpu/metal/DrawableBacklogTests.mm" "${haylen_tests_dir}/gpu/metal/DrawableWaitsTests.mm" "${haylen_tests_dir}/gpu/metal/SwapchainTests.mm" "${haylen_tests_dir}/gpu/metal/WindowLayerTests.mm" "${haylen_tests_dir}/gpu/support/metal/MetalImageOwner.mm" "${haylen_tests_dir}/gpu/support/metal/MetalNativeCommands.mm")
  set_source_files_properties("${haylen_tests_dir}/gpu/metal/CommandFailureTests.mm" "${haylen_tests_dir}/gpu/metal/MetalLibrariesTests.mm" "${haylen_tests_dir}/gpu/metal/BackgroundCompilesTests.mm" "${haylen_tests_dir}/gpu/metal/ProgramFunctionsTests.mm" "${haylen_tests_dir}/gpu/metal/LibraryCacheTests.mm" "${haylen_tests_dir}/gpu/metal/DrawableBacklogTests.mm" "${haylen_tests_dir}/gpu/metal/DrawableWaitsTests.mm" "${haylen_tests_dir}/gpu/metal/SwapchainTests.mm" "${haylen_tests_dir}/gpu/metal/WindowLayerTests.mm" "${haylen_tests_dir}/gpu/support/metal/MetalImageOwner.mm" "${haylen_tests_dir}/gpu/support/metal/MetalNativeCommands.mm" PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_link_libraries(haylen-gpu-tests PRIVATE "-framework Metal")
endif()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(X11 REQUIRED)
  target_link_libraries(haylen-gpu-tests PRIVATE X11::X11)
endif()
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/conformance.glsl" SYMBOL getConformanceShader)
# The terms of the reflection of the shader library of 3D compile into the programs that write them, so the tests compare each one with its formula.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/brdf-terms.glsl" SYMBOL getBrdfTermsShader)
# The compute program that follows rays through a traced scene of 3D, which the tests compare with a search through every triangle.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/traced-rays.glsl" SYMBOL getTracedRaysShader)
# The materials of the image tests compile into every variant of a material that the shader library declares, the way the tooling compiles the materials of apps.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/scattered-sampling.glsl" SYMBOL getScatteredSamplingShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/backdrop-shift.glsl" SYMBOL getBackdropShiftShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/target-depth.glsl" SYMBOL getTargetDepthShader)
# The surface shaders of the image tests of 3D compile into the variants that their sources declare for the draws of their tests, in place of every variant of the surface contract.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/pushed-surface.glsl" SYMBOL getPushedSurfaceShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/surface-hooked.glsl" SYMBOL getHookedSurfaceShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/scene-surface.glsl" SYMBOL getSceneSurfaceShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/marched-sphere.glsl" SYMBOL getMarchedSphereShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/surface-parameters.glsl" SYMBOL getParametersSurfaceShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/surface-attributes.glsl" SYMBOL getAttributesSurfaceShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/timed-surface.glsl" SYMBOL getTimedSurfaceShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/facing-surface.glsl" SYMBOL getFacingSurfaceShader)
# A material graph declares no variants of its own, so the features that its test never draws with stay out of its package.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/graph-surface.materialgraph" SYMBOL getGraphSurfaceShader WITHOUT additive caster caustics color coverage extensions gbuffer logdepth mask moments morph motion occlusion outline pcss preskinned reveal shadows shells skin soft stereo tangent transmission transmittance)
# The graph that the model tool writes for the wall of the glTF file beside it, as `ModelPreparerTest` checks, compiles as the build of an app compiles it.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/texture-procedural-wall.materialgraph" SYMBOL getProceduralWallShader WITHOUT additive caster caustics color coverage extensions gbuffer logdepth mask moments morph motion occlusion outline pcss preskinned reveal shadows shells skin soft stereo tangent transmission transmittance)
# The raw shaders of the image tests of 3D compile into the variants that the raw library declares, or that their sources declare, the way the tooling compiles the raw shaders of apps.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/raw-pattern.glsl" SYMBOL getRawPatternShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/raw-sphere.glsl" SYMBOL getRawSphereShader)
# The simulation of the tests steps in fragment programs, and the raw shader beside it places the vertices of a mesh by one of its states.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/simulation.glsl" SYMBOL getSimulationShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/gpu/shaders/raw-states.glsl" SYMBOL getRawStatesShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/sky-faces.glsl" SYMBOL getSkyFacesShader)
# The compute program of the module of 3D particles that the tests add.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/particles-drift3d.glsl" SYMBOL getParticleDrift3DShader)
# The tone mapping of the image tests of 3D compiles into the eight variants of a tone mapping that the shader library declares, the way the tooling compiles the tone mappings of apps.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/soft-tone.glsl" SYMBOL getSoftToneShader)
# The post materials of the image tests of 3D compile into their programs and the variants that their sources declare, the way the tooling compiles the post materials of apps.
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/post-scanlines.glsl" SYMBOL getPostScanlinesShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/antialiasing-gather.glsl" SYMBOL getAntialiasingGatherShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/effect-corners.glsl" SYMBOL getEffectCornersShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/post-glow.glsl" SYMBOL getPostGlowShader)
haylen_compile_shader(haylen-gpu-tests SOURCE "${haylen_tests_dir}/data/shaders/post-parameters.glsl" SYMBOL getPostParametersShader)
haylen_join_shaders(haylen-gpu-test-shaders haylen-gpu-tests)
haylen_open_shader_files(haylen-gpu-tests haylen-shader-files)
# The reference cases of the 3D renderer read the glTF files of the grid of materials, of the textured cube and of the core of glTF from the program itself, so every platform reads them without files beside the tests.
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/material-grid.glb" getMaterialGridModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/textured-materials.glb" getTexturedMaterialsModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/primitive-modes.gltf" getPrimitiveModesModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/accessor-types.gltf" getAccessorTypesModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/samplers.gltf" getSamplersModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/interleaved.glb" getInterleavedModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/cube.glb" getCubeModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/cylinder.glb" getCylinderModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/icosphere.glb" getIcosphereModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/scaled-nodes.glb" getScaledNodesModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/morph.glb" getMorphModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/character.glb" getCharacterModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/character-morph.glb" getMorphedCharacterModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/hierarchy.glb" getHierarchyModel)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/camera-light.gltf" getCameraLightModel)
# The wall whose procedural graph a texture paints or a surface shader draws.
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/gltf/content/texture-procedural-wall.gltf" getProceduralWallModel)
# The textures of Basis Universal reach every device from the program itself, which transcodes them to the formats that the device samples.
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/images/basis-opaque-etc1s.ktx2" getBasisOpaqueTexture)
haylen_embed_file(haylen-gpu-tests "${haylen_tests_dir}/data/images/basis-alpha-uastc.ktx2" getBasisAlphaTexture)
haylen_enable_warnings(haylen-gpu-tests)
if(MSVC)
  # MSVC puts every template instance and every inline function in a section of its own, so the largest sources of these tests pass the 65279 sections of its plain object format.
  target_compile_options(haylen-gpu-tests PRIVATE /bigobj)
endif()
# The drivers of a laptop with two GPUs read which one the tests want from variables of the executable itself, which the variable `HAYLEN_TEST_GPU_LOW_POWER` turns to the integrated GPU.
if(WIN32)
  target_sources(haylen-gpu-tests PRIVATE "${HAYLEN_ENGINE_DIR}/src/gpu/windows/AdapterPreferenceExports.cpp")
endif()

# An iOS or tvOS device starts no plain executable, so there the tests are a signed app that carries the reference images and keeps its results in its container, which `haylen engine test --gpu` installs, launches and copies the results back from.
if(HAYLEN_PLATFORM MATCHES "^(ios|tvos)$" AND NOT HAYLEN_CATALYST AND NOT CMAKE_OSX_SYSROOT MATCHES "[Ss]imulator")
  # The references keep their folders, such as `3d/` of the reference cases of the 3D renderer, inside the folder `gpu` of the resources.
  file(GLOB_RECURSE haylen_gpu_references CONFIGURE_DEPENDS RELATIVE "${haylen_tests_dir}/data/gpu" "${haylen_tests_dir}/data/gpu/*.png" "${haylen_tests_dir}/data/gpu/*.pfm")
  list(TRANSFORM haylen_gpu_references PREPEND "${haylen_tests_dir}/data/gpu/" OUTPUT_VARIABLE haylen_gpu_reference_files)
  target_sources(haylen-gpu-tests PRIVATE
    "${haylen_tests_dir}/gpu/apple/GpuTestApp.mm"
    "${haylen_tests_dir}/gpu/apple/GpuTestFiles.mm"
    "${haylen_tests_dir}/gpu/apple/GpuTestMain.cpp"
    "${haylen_tests_dir}/gpu/apple/HaylenGpuTestSceneDelegate.mm"
    "${haylen_tests_dir}/gpu/apple/TestShaders.mm"
    "${haylen_tests_dir}/gpu/support/GpuTestProgram.cpp"
    ${haylen_gpu_reference_files}
  )
  foreach(haylen_gpu_reference IN LISTS haylen_gpu_references)
    get_filename_component(haylen_gpu_reference_folder "Resources/gpu/${haylen_gpu_reference}" DIRECTORY)
    set_source_files_properties("${haylen_tests_dir}/data/gpu/${haylen_gpu_reference}" PROPERTIES MACOSX_PACKAGE_LOCATION "${haylen_gpu_reference_folder}")
  endforeach()
  # The app carries the shader packages of 3D of the build, which the engine fixtures play with.
  get_target_property(haylen_gpu_shaders haylen-engine HAYLEN_SHADER_FILES)
  target_sources(haylen-gpu-tests PRIVATE ${haylen_gpu_shaders})
  set_source_files_properties(${haylen_gpu_shaders} PROPERTIES GENERATED ON MACOSX_PACKAGE_LOCATION "Resources/shaders/haylen-shaders")
  set_target_properties(haylen-gpu-tests PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>"
    MACOSX_BUNDLE ON
    MACOSX_BUNDLE_INFO_PLIST "${haylen_tests_dir}/gpu/apple/Info.plist.in"
    MACOSX_BUNDLE_BUNDLE_NAME "Haylen GPU Tests"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.haylen.app.gputests"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "1.0"
    MACOSX_BUNDLE_BUNDLE_VERSION "1"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "com.haylen.app.gputests"
    XCODE_ATTRIBUTE_CODE_SIGN_STYLE "Automatic"
  )
  target_link_libraries(haylen-gpu-tests PRIVATE GTest::gtest "-framework UIKit")
elseif(ANDROID)
  # The library goes into an APK that `haylen engine test --gpu` packages with the reference images as assets, installs and launches, and whose results it copies back from the files of the app.
  set_target_properties(haylen-gpu-tests PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
  target_sources(haylen-gpu-tests PRIVATE
    "${haylen_tests_dir}/gpu/android/GpuTestActivity.cpp"
    "${haylen_tests_dir}/gpu/android/GpuTestFiles.cpp"
    "${haylen_tests_dir}/gpu/android/GpuTestMain.cpp"
    "${haylen_tests_dir}/gpu/android/MobileSystemTests.cpp"
    "${haylen_tests_dir}/gpu/android/TestShaders.cpp"
    "${haylen_tests_dir}/gpu/android/VideoBufferTests.cpp"
    "${haylen_tests_dir}/gpu/support/android/VideoBuffer.cpp"
    "${haylen_tests_dir}/gpu/support/GpuTestProgram.cpp"
  )
  # The tests write the planes of video through a call that newer systems than the oldest one of the engine have, which links weakly behind its check.
  set_source_files_properties("${haylen_tests_dir}/gpu/support/android/VideoBuffer.cpp" PROPERTIES COMPILE_DEFINITIONS "__ANDROID_UNAVAILABLE_SYMBOLS_ARE_WEAK__")
  target_link_libraries(haylen-gpu-tests PRIVATE GTest::gtest android log)
  # The APK carries the library without its debug information, which would not fit the storage of small devices and emulators, while the tree keeps the whole library for the symbols of crashes.
  add_custom_command(TARGET haylen-gpu-tests POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/bin/stripped"
    COMMAND "${CMAKE_STRIP}" --strip-debug "$<TARGET_FILE:haylen-gpu-tests>" -o "${CMAKE_BINARY_DIR}/bin/stripped/libhaylen-gpu-tests.so"
    VERBATIM
  )
elseif(EMSCRIPTEN)
  # The page preloads the reference images into its files and reads the images of the scenes that differ from them, at folders of their own.
  set_target_properties(haylen-gpu-tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/web/GpuTestFiles.cpp" "${haylen_tests_dir}/gpu/web/TestShaders.cpp")
  target_link_libraries(haylen-gpu-tests PRIVATE GTest::gtest_main)
else()
  # The simulators of iOS and tvOS run the tests as a plain executable that `simctl spawn` starts, never as an app bundle, which finds the reference images and its output folder in the paths file next to it, as the program of a machine does.
  set_target_properties(haylen-gpu-tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>" MACOSX_BUNDLE OFF)
  target_sources(haylen-gpu-tests PRIVATE "${haylen_tests_dir}/gpu/support/GpuTestFiles.cpp" "${haylen_tests_dir}/support/TestPaths.cpp" "${haylen_tests_dir}/support/TestProgram.cpp" "${haylen_tests_dir}/support/TestShaders.cpp")
  target_link_libraries(haylen-gpu-tests PRIVATE GTest::gtest)
  include("${haylen_tests_dir}/cmake/test-paths.cmake")
  get_filename_component(haylen_gpu_tests_shaders "${HAYLEN_SHADERS_DIR}" DIRECTORY)
  haylen_write_test_paths(haylen-gpu-tests data "${haylen_tests_dir}/data" gpuTestOutput "${CMAKE_BINARY_DIR}/gpu-test-output" shaders "${haylen_gpu_tests_shaders}")
endif()

# On the web the tests run in the page of `tests/web/gpu-tests.html`, which names the API through the environment and reads the images of the scenes that differ from their files as the runtime exits, before the files close. They wait for the GPU in turns of the event loop of the browser through the promise integration of WebAssembly, and read the reference images and the shader packages of 3D that the page preloads into the folders `/gpu` and `/shaders` of its files.
if(EMSCRIPTEN)
  target_link_options(haylen-gpu-tests PRIVATE
    -sJSPI
    -sEXIT_RUNTIME=1
    -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=1048576
    "-sEXPORTED_RUNTIME_METHODS=[ENV,FS,addOnExit]"
    "--preload-file=${haylen_tests_dir}/data/gpu@/gpu"
    "--preload-file=${HAYLEN_SHADERS_DIR}@/shaders/haylen-shaders"
  )
  # The link writes the preloaded files into the data file of the page, so a change to a reference image or a shader package links the page again.
  file(GLOB_RECURSE haylen_gpu_web_references CONFIGURE_DEPENDS "${haylen_tests_dir}/data/gpu/*")
  get_target_property(haylen_gpu_web_shaders haylen-engine HAYLEN_SHADER_FILES)
  set_property(TARGET haylen-gpu-tests APPEND PROPERTY LINK_DEPENDS "${haylen_tests_dir}/web/gpu-tests.html" ${haylen_gpu_web_references} ${haylen_gpu_web_shaders})
  add_custom_command(TARGET haylen-gpu-tests POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${haylen_tests_dir}/web/gpu-tests.html" "$<TARGET_FILE_DIR:haylen-gpu-tests>/gpu-tests.html"
    VERBATIM
  )
endif()
