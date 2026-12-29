# The Metal device of macOS, iOS, iPadOS, Mac Catalyst, tvOS and visionOS, in Objective-C++ with automatic reference counting.
set(haylen_gpu_metal_sources
  "${CMAKE_CURRENT_LIST_DIR}/BackgroundCompiles.mm"
  "${CMAKE_CURRENT_LIST_DIR}/Capturer.mm"
  "${CMAKE_CURRENT_LIST_DIR}/CommandFailure.mm"
  "${CMAKE_CURRENT_LIST_DIR}/Device.mm"
  "${CMAKE_CURRENT_LIST_DIR}/EncoderState.mm"
  "${CMAKE_CURRENT_LIST_DIR}/Formats.mm"
  "${CMAKE_CURRENT_LIST_DIR}/FrameFence.mm"
  "${CMAKE_CURRENT_LIST_DIR}/HaylenDisplayLinkDelegate.mm"
  "${CMAKE_CURRENT_LIST_DIR}/HaylenFrameHold.mm"
  "${CMAKE_CURRENT_LIST_DIR}/LibraryCache.mm"
  "${CMAKE_CURRENT_LIST_DIR}/PassCounters.mm"
  "${CMAKE_CURRENT_LIST_DIR}/ProgramFunctions.mm"
  "${CMAKE_CURRENT_LIST_DIR}/Staging.mm"
  "${CMAKE_CURRENT_LIST_DIR}/Swapchain.mm"
  "${CMAKE_CURRENT_LIST_DIR}/UploadMemory.mm"
)
set_source_files_properties(${haylen_gpu_metal_sources} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
target_sources(haylen-gpu PRIVATE ${haylen_gpu_metal_sources})
target_link_libraries(haylen-gpu PRIVATE "-framework CoreGraphics" "-framework CoreVideo" "-framework Foundation" "-framework Metal" "-framework QuartzCore")
target_compile_definitions(haylen-gpu PUBLIC HAYLEN_GPU_METAL)

# On visionOS the device draws the immersive spaces of the app into the drawables of the compositor of the system.
if(CMAKE_SYSTEM_NAME STREQUAL "visionOS")
  set(haylen_gpu_compositor_sources "${HAYLEN_ENGINE_DIR}/src/gpu/compositor/Drawables.mm")
  set_source_files_properties(${haylen_gpu_compositor_sources} PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
  target_sources(haylen-gpu PRIVATE ${haylen_gpu_compositor_sources})
  target_link_libraries(haylen-gpu PRIVATE "-framework CompositorServices")
endif()
