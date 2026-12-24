# The rules of the hardware buffers of Android that hold the frames of producers, which the devices of Vulkan and OpenGL ES add once to `haylen-gpu` on Android.
include_guard(GLOBAL)

target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/FrameBuffers.cpp")
