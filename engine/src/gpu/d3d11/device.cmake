# The device of Direct3D 11, which "haylen-gpu" compiles when "HAYLEN_GRAPHICS_APIS" names "direct3D11".
include("${CMAKE_CURRENT_LIST_DIR}/../direct3d/direct3d.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/../renderdoc/renderdoc.cmake")

target_sources(haylen-gpu PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/BlockCopier.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Device.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/GpuTimer.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Staging.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/StateObjects.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/UploadRing.cpp"
)
target_compile_definitions(haylen-gpu PUBLIC HAYLEN_GPU_DIRECT3D11)
target_link_libraries(haylen-gpu PRIVATE d3d11)

# The GPU tests draw into textures that they make with Direct3D 11 themselves.
list(APPEND HAYLEN_GPU_TEST_SOURCES "${HAYLEN_ENGINE_DIR}/tests/gpu/support/d3d11/Direct3D11ImageOwner.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/d3d11/Direct3D11NativeCommands.cpp")
