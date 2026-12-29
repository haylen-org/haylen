# The OpenGL device, which draws through OpenGL 4.3 core, OpenGL ES 3.0 or WebGL2, the APIs `openGl`, `openGlEs` and `webGl2` of the build. It loads the entry points it calls through the context of the platform, so it links no OpenGL library.
include_guard(GLOBAL)

target_sources(haylen-gpu PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/Conversions.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DebugOutput.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Device.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DrawnClear.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/DrawnResolve.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/FramebufferCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Gl.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/GpuTimer.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ProgramDeletions.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ScaledDrawable.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/ShaderProgram.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Staging.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/StateCache.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/UniformRing.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/UploadRing.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/VertexArray.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/WindowFrames.cpp"
)
# The frames that present with the transactions of the window draw into the hardware buffers of Android, which the other systems lack.
if(ANDROID)
  include("${CMAKE_CURRENT_LIST_DIR}/../android/android.cmake")
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/android/HardwareBuffers.cpp")
else()
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/unavailable/HardwareBuffers.cpp")
endif()

# Linux completes the handles of a context of GLX with its framebuffer configuration and its visual, which a runtime that composes what the context draws binds to and whose list GLX hands out in memory of Xlib.
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(X11 REQUIRED)
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/GlxConfig.cpp")
  target_include_directories(haylen-gpu SYSTEM PRIVATE "${X11_X11_INCLUDE_PATH}")
else()
  target_sources(haylen-gpu PRIVATE "${CMAKE_CURRENT_LIST_DIR}/unavailable/GlxConfig.cpp")
endif()

# Desktops and Android capture the frames of OpenGL through RenderDoc, while browsers offer no capture tool to the page.
if(NOT EMSCRIPTEN)
  include("${CMAKE_CURRENT_LIST_DIR}/../renderdoc/renderdoc.cmake")
endif()

foreach(api IN ITEMS openGl openGlEs webGl2)
  if(api IN_LIST HAYLEN_GRAPHICS_APIS)
    string(TOUPPER "${api}" definition)
    target_compile_definitions(haylen-gpu PUBLIC "HAYLEN_GPU_${definition}")
  endif()
endforeach()

# The GPU tests and the benchmarks draw through an offscreen context of EGL on Linux and Android, of WGL on Windows and of the canvas of the page on the web, where only the conformance suite runs, since the tests of the device make OpenGL and OpenGL ES contexts. The conformance suite draws into textures that it makes in the context itself.
list(APPEND HAYLEN_GPU_TEST_SOURCES "${HAYLEN_ENGINE_DIR}/tests/gpu/support/opengl/OpenGlImageOwner.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/support/opengl/OpenGlNativeCommands.cpp")
if(EMSCRIPTEN)
  list(APPEND HAYLEN_GPU_OFFSCREEN_SOURCES "${HAYLEN_ENGINE_DIR}/tests/support/web/OffscreenGlContext.cpp")
else()
  list(APPEND HAYLEN_GPU_TEST_SOURCES
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/DebugOutputTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/DeviceTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/GpuTimerTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/DrawnClearTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/ScaledDrawableTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/ShaderProgramTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/StateCacheTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/UniformRingTests.cpp"
    "${HAYLEN_ENGINE_DIR}/tests/gpu/opengl/UploadRingTests.cpp"
  )
  if(WIN32)
    list(APPEND HAYLEN_GPU_OFFSCREEN_SOURCES "${HAYLEN_ENGINE_DIR}/tests/support/windows/OffscreenGlContext.cpp")
    list(APPEND HAYLEN_GPU_OFFSCREEN_LIBRARIES opengl32)
  else()
    list(APPEND HAYLEN_GPU_OFFSCREEN_SOURCES "${HAYLEN_ENGINE_DIR}/tests/support/OffscreenGlContext.cpp")
    list(APPEND HAYLEN_GPU_OFFSCREEN_LIBRARIES EGL)
    # A context of Android asks for the version that the contexts of apps ask for there.
    if(ANDROID)
      list(APPEND HAYLEN_GPU_OFFSCREEN_LIBRARIES haylen-system-readers)
      # The context that apps draw through takes the window of an image reader, since no test has the window of an activity.
      list(APPEND HAYLEN_GPU_TEST_SOURCES "${HAYLEN_ENGINE_DIR}/src/runtime/android/EglContext.cpp" "${HAYLEN_ENGINE_DIR}/tests/gpu/android/EglContextTests.cpp")
    endif()
  endif()
endif()

# The web players reach the functions of WebGL2 through the address of each function, which the context of the page hands over.
if(EMSCRIPTEN)
  target_link_options(haylen-gpu INTERFACE -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2 -sGL_ENABLE_GET_PROC_ADDRESS=1)
endif()
