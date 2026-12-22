# The WebGPU device draws through the WebGPU C API of the port of Dawn for Emscripten, which the web builds compile against and link through the port file of the package that `haylen-dependencies.cmake` pins, and the users of an SDK through the copy of the package that the SDK installs.
target_sources(haylen-gpu PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/BindGroupCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Connection.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Conversions.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Device.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DrawEncoder.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/GpuTimer.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/MipmapGenerator.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/PassTimeline.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ScaledDrawable.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/StageConstants.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Staging.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Swapchain.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/UploadRing.cpp"
)
target_compile_definitions(haylen-gpu PUBLIC HAYLEN_GPU_WEBGPU)
target_compile_options(haylen-gpu PUBLIC "--use-port=${emdawnwebgpu_SOURCE_DIR}/emdawnwebgpu.port.py")
target_link_options(haylen-gpu INTERFACE "--use-port=${emdawnwebgpu_SOURCE_DIR}/emdawnwebgpu.port.py")

# The GPU tests of the web check how the timeline of the device turns timestamps into the time of a frame, and draw into textures that they make with WebGPU themselves.
list(APPEND HAYLEN_GPU_TEST_SOURCES "${HAYLEN_ENGINE_DIR}/tests/gpu/webgpu/PassTimelineTests.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/webgpu/WebGpuImageOwner.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/webgpu/WebGpuNativeCommands.cpp")
