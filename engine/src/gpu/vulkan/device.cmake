# The Vulkan device of Windows, Linux and Android. It opens the Vulkan loader of the system at run time through volk, so no Vulkan SDK is needed to build or run the engine, and allocates its memory through the Vulkan Memory Allocator.
include("${CMAKE_CURRENT_LIST_DIR}/../renderdoc/renderdoc.cmake")
target_sources(haylen-gpu PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/Context.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Conversions.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DescriptorCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Device.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ImageLayouts.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Instance.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/LayoutCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ComputeBuild.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/PipelineBuild.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/PipelineCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/PreparedModules.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ReadbackQueue.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Retired.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/RenderPassCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/RequestedFeatures.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Staging.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Swapchain.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/UploadMemory.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/WindowFrames.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/YcbcrConversions.cpp"
)
# The buffers of the platform are the hardware buffers of Android, which the frames that present with the transactions of the window draw into and video frames come in, the shared textures of Direct3D 11 of the video frames of Windows and the DMA-BUFs of the video frames of Linux.
if(ANDROID)
  include("${CMAKE_CURRENT_LIST_DIR}/../android/android.cmake")
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/android/HardwareBuffers.cpp")
elseif(WIN32)
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/windows/HardwareBuffers.cpp")
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/linux/HardwareBuffers.cpp")
else()
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/unavailable/HardwareBuffers.cpp")
endif()
# The Android Frame Pacing library presents the frames of Android at the pace of the display.
if(ANDROID)
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/android/LibraryPacer.cpp" "${CMAKE_CURRENT_LIST_DIR}/android/SwapPacer.cpp")
  target_link_libraries(haylen-gpu PRIVATE haylen-frame-pacing)
else()
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/unavailable/SwapPacer.cpp")
endif()
target_link_libraries(haylen-gpu PRIVATE haylen-vulkan-memory-allocator)
target_compile_definitions(haylen-gpu PUBLIC HAYLEN_GPU_VULKAN)

# The GPU tests run the render passes of GPUs without dynamic rendering on every machine with Vulkan, and draw into images that they make with Vulkan themselves.
list(APPEND HAYLEN_GPU_TEST_SOURCES "${HAYLEN_ENGINE_DIR}/tests/gpu/vulkan/VulkanDeviceTests.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/vulkan/VulkanImageOwner.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/vulkan/VulkanNativeCommands.cpp")
list(APPEND HAYLEN_GPU_TEST_LIBRARIES haylen-vulkan-memory-allocator)
