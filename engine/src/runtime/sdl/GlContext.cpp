#include "runtime/sdl/GlContext.hpp"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>

#if defined(_WIN32)
#include <windows.h>
#endif

#include "haylen/core/Log.hpp"

#if defined(__EMSCRIPTEN__)
#include "runtime/web/GlColorSpace.hpp"
#include "runtime/web/GlContextLoss.hpp"
#endif

namespace haylen::platform::sdl {

GlContext::GlContext(SDL_Window* value) : window(value), context(SDL_GL_CreateContext(value)) {
    if (context == nullptr) {
        throw std::runtime_error("The window could not create its OpenGL context, since the driver of the GPU refuses the version or the pixel format that the app asks for. Update the driver, or let the app draw through another graphics API.");
    }
#if defined(__EMSCRIPTEN__)
    platform::web::GlContextLoss::watch(reinterpret_cast<EMSCRIPTEN_WEBGL_CONTEXT_HANDLE>(context));
#endif
}

GlContext::GlContext(SDL_Window* value, const GlContext& shared) noexcept : window(value), context(shared.context), owned(false) {}

GlContext::~GlContext() {
    if (owned) {
        SDL_GL_DestroyContext(context);
    }
}

void GlContext::makeCurrent() {
    if (!SDL_GL_MakeCurrent(window, context)) {
        throw std::runtime_error("The window could not make its OpenGL context current.");
    }
}

void GlContext::swapBuffers() {
    if (!SDL_GL_SwapWindow(window)) {
        throw std::runtime_error("The window could not show the frame that its OpenGL context drew.");
    }
}

// A driver that refuses to turn vertical sync off keeps the frames at the pace of the display, which the log tells once.
void GlContext::setSwapInterval(int value) {
    if (SDL_GL_SetSwapInterval(value) || std::exchange(intervalRefused, true)) {
        return;
    }

    core::Log::warning("The OpenGL driver refuses the swap interval {}, so the window keeps the one it had.", value);
}

#if defined(__EMSCRIPTEN__)
bool GlContext::isLost() const {
    return platform::web::GlContextLoss::isLost(reinterpret_cast<EMSCRIPTEN_WEBGL_CONTEXT_HANDLE>(context));
}

int GlContext::getLossCount() const noexcept {
    return platform::web::GlContextLoss::getLossCount(reinterpret_cast<EMSCRIPTEN_WEBGL_CONTEXT_HANDLE>(context));
}

void GlContext::restore() {
    platform::web::GlContextLoss::restore(reinterpret_cast<EMSCRIPTEN_WEBGL_CONTEXT_HANDLE>(context));
}

std::string GlContext::showDisplayP3() {
    return platform::web::GlColorSpace::showDisplayP3(reinterpret_cast<EMSCRIPTEN_WEBGL_CONTEXT_HANDLE>(context));
}
#endif

// The function wglGetProcAddress of Windows answers 1, 2, 3 or -1 instead of null for some functions, such as those of OpenGL 1.1, which opengl32.dll exports itself, and SDL hands those answers on.
void* GlContext::getProcAddress(const char* name) {
    void* address = reinterpret_cast<void*>(SDL_GL_GetProcAddress(name));
#if defined(_WIN32)
    const auto value = reinterpret_cast<std::intptr_t>(address);
    if (value >= -1 && value <= 3) {
        return reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"opengl32.dll"), name));
    }
#endif
    return address;
}

// SDL draws OpenGL through WGL on Windows, and on Linux through EGL or through GLX of X11, whose configuration the OpenGL device finds from the context. The other systems hand their contexts to no runtime.
gpu::NativeHandles GlContext::getNativeHandles() const {
#if defined(_WIN32)
    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    return {.windowing = gpu::Windowing::Wgl, .display = toHandle(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_WIN32_HDC_POINTER, nullptr)), .context = toHandle(context)};
#elif defined(__linux__)
    if (const SDL_EGLDisplay display = SDL_EGL_GetCurrentDisplay(); display != nullptr) {
        return {.windowing = gpu::Windowing::Egl, .display = toHandle(display), .config = toHandle(SDL_EGL_GetCurrentConfig()), .context = toHandle(context), .drawable = toHandle(SDL_EGL_GetWindowSurface(window))};
    }

    const SDL_PropertiesID properties = SDL_GetWindowProperties(window);
    const auto drawable = static_cast<std::uint64_t>(SDL_GetNumberProperty(properties, SDL_PROP_WINDOW_X11_WINDOW_NUMBER, 0));
    return {.windowing = gpu::Windowing::Glx, .display = toHandle(SDL_GetPointerProperty(properties, SDL_PROP_WINDOW_X11_DISPLAY_POINTER, nullptr)), .context = toHandle(context), .drawable = drawable};
#else
    return {};
#endif
}

std::uint64_t GlContext::toHandle(const void* pointer) noexcept {
    return static_cast<std::uint64_t>(reinterpret_cast<std::uintptr_t>(pointer));
}

} // namespace haylen::platform::sdl
