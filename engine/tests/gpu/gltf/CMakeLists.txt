# The tests of the official sample models of glTF load, draw and write each of them on every graphics API of the build that starts on this machine, or on the one that `HAYLEN_TEST_GRAPHICS_API` names. They need a GPU and the samples, which `haylen engine test --gltf` downloads, so CTest never runs them.
set(haylen_tests_dir "${HAYLEN_ENGINE_DIR}/tests")
add_executable(haylen-gltf-tests
  "${haylen_tests_dir}/gpu/gltf/SampleModels3DTests.cpp"
  "${haylen_tests_dir}/gpu/support/GpuFixture.cpp"
  "${haylen_tests_dir}/gpu/support/GpuTestFiles.cpp"
  "${haylen_tests_dir}/gpu/support/ImageComparison.cpp"
  "${haylen_tests_dir}/gpu/support/LoggedErrors.cpp"
  "${haylen_tests_dir}/gpu/support/OffscreenSurface.cpp"
  "${haylen_tests_dir}/gpu/support/SampleView3D.cpp"
  "${haylen_tests_dir}/gpu/support/ViewCapture3D.cpp"
  "${haylen_tests_dir}/support/EngineFixture.cpp"
  "${haylen_tests_dir}/support/Environment.cpp"
  "${haylen_tests_dir}/support/EventLoop.cpp"
  "${haylen_tests_dir}/support/TemporaryDirectory.cpp"
  "${haylen_tests_dir}/support/TestDevice.cpp"
  "${haylen_tests_dir}/support/TestFiles.cpp"
  "${haylen_tests_dir}/support/TestPaths.cpp"
  "${haylen_tests_dir}/support/TestProgram.cpp"
  "${haylen_tests_dir}/support/TestShaders.cpp"
  ${HAYLEN_GPU_OFFSCREEN_SOURCES}
)
set_target_properties(haylen-gltf-tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>")
target_link_libraries(haylen-gltf-tests PRIVATE haylen::engine haylen-built-in-plugins haylen::headless haylen::gpu haylen-harfbuzz ${HAYLEN_GPU_TEST_LIBRARIES} ${HAYLEN_GPU_OFFSCREEN_LIBRARIES} GTest::gtest)
target_include_directories(haylen-gltf-tests PRIVATE "${haylen_tests_dir}" "${HAYLEN_ENGINE_DIR}/src")
haylen_compile_shader(haylen-gltf-tests SOURCE "${haylen_tests_dir}/gpu/shaders/conformance.glsl" SYMBOL getConformanceShader)
haylen_join_shaders(haylen-gltf-test-shaders haylen-gltf-tests)
haylen_open_shader_files(haylen-gltf-tests haylen-shader-files)
haylen_enable_warnings(haylen-gltf-tests)
# The tests of Windows load the software adapter of Direct3D that the tooling pins, and no other system has one to load.
if(WIN32)
  target_sources(haylen-gltf-tests PRIVATE "${haylen_tests_dir}/gpu/support/windows/SoftwareAdapter.cpp")
else()
  target_sources(haylen-gltf-tests PRIVATE "${haylen_tests_dir}/gpu/support/SoftwareAdapter.cpp")
endif()
# The manifest of the engine makes the paths of the program UTF-8 on Windows, since the name of a sample holds letters beyond ASCII, and the exports tell the drivers of a laptop with two GPUs which one the tests want.
if(WIN32)
  target_sources(haylen-gltf-tests PRIVATE "${HAYLEN_ENGINE_DIR}/platform/windows/haylen.manifest" "${HAYLEN_ENGINE_DIR}/src/gpu/windows/AdapterPreferenceExports.cpp")
endif()

include("${haylen_tests_dir}/cmake/test-paths.cmake")
get_filename_component(haylen_gltf_tests_shaders "${HAYLEN_SHADERS_DIR}" DIRECTORY)
haylen_write_test_paths(haylen-gltf-tests data "${haylen_tests_dir}/data" gltfTestOutput "${CMAKE_BINARY_DIR}/gltf-test-output" shaders "${haylen_gltf_tests_shaders}")
