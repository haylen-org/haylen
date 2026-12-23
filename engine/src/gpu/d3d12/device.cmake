# The device of Direct3D 12, which "haylen-gpu" compiles when "HAYLEN_GRAPHICS_APIS" names "direct3D12".
include("${CMAKE_CURRENT_LIST_DIR}/../direct3d/direct3d.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../renderdoc/renderdoc.cmake")

target_sources(haylen-gpu PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/BufferArena.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Capturer.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DescriptorHeap.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DescriptorRing.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Device.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ExtendedRangePass.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/GpuTimer.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/MipmapGenerator.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/PipelineLibrary.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/PipelineSource.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/RootSignatures.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Staging.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/StateDescriptions.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/UploadMemory.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ViewInstancing.cpp"
)
target_compile_definitions(haylen-gpu PUBLIC HAYLEN_GPU_DIRECT3D12)
target_link_libraries(haylen-gpu PRIVATE d3d12)

# The GPU tests draw into textures that they make with Direct3D 12 themselves.
list(APPEND HAYLEN_GPU_TEST_SOURCES "${HAYLEN_ENGINE_DIR}/tests/gpu/support/d3d12/Direct3D12ImageOwner.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/d3d12/Direct3D12NativeCommands.cpp")
