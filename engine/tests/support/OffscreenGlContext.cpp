#include "support/OffscreenGlContext.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>

#include <array>
#include <format>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

#if defined(__ANDROID__)
#include "runtime/android/GlesVersion.hpp"
#endif

namespace haylen::test {

// A pixel buffer or a native window of the configuration of the context, which the context draws into once it is current on it.
class OffscreenGlContext::Drawable final : public gpu::GlContext {
  public:
    Drawable(EGLDisplay owner, EGLConfig bufferConfig, EGLContext shared, int pixelsWide, int pixelsHigh) : display(owner), context(shared) {
        const std::array<EGLint, 5> attributes{EGL_WIDTH, pixelsWide, EGL_HEIGHT, pixelsHigh, EGL_NONE};
        surface = eglCreatePbufferSurface(display, bufferConfig, attributes.data());
        if (surface == EGL_NO_SURFACE) {
            throw std::runtime_error("EGL could not make another pixel buffer of the context.");
        }
    }

    Drawable(EGLDisplay owner, EGLConfig windowConfig, EGLContext shared, EGLNativeWindowType native) : display(owner), context(shared), window(true) {
        surface = eglCreateWindowSurface(display, windowConfig, native, nullptr);
        if (surface == EGL_NO_SURFACE) {
            throw std::runtime_error(std::format("EGL could not make a surface of the context over the native window, with the error 0x{:X}.", eglGetError()));
        }
    }

    ~Drawable() override {
        eglDestroySurface(display, surface);
    }

    void makeCurrent() override {
        OffscreenGlContext::check(eglMakeCurrent(display, surface, surface, context) == EGL_TRUE, "make another pixel buffer of the context current");
    }

    void swapBuffers() override {
        OffscreenGlContext::check(eglSwapBuffers(display, surface) == EGL_TRUE, "swap another pixel buffer of the context");
    }

    void setSwapInterval(int value) override {
        if (window) {
            OffscreenGlContext::check(eglSwapInterval(display, value) == EGL_TRUE, "set the swap interval of a native window of the context");
        }
    }

    void* getProcAddress(const char* name) override {
        return reinterpret_cast<void*>(eglGetProcAddress(name));
    }

  private:
    EGLDisplay display;
    EGLContext context;
    EGLSurface surface = EGL_NO_SURFACE;
    bool window = false;
};

// Mesa without a display server draws through its surfaceless platform, and Android has one display.
OffscreenGlContext::OffscreenGlContext(gpu::Api api, int pixelsWide, int pixelsHigh) : width(pixelsWide), height(pixelsHigh) {
#if defined(__ANDROID__)
    EGLDisplay made = eglGetDisplay(EGL_DEFAULT_DISPLAY);
#else
    EGLDisplay made = eglGetPlatformDisplay(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr);
#endif
    if (made == EGL_NO_DISPLAY || eglInitialize(made, nullptr, nullptr) == EGL_FALSE) {
        throw std::runtime_error("EGL has no display on this machine.");
    }

    display = made;

    const bool desktop = api == gpu::Api::OpenGl;
    if (eglBindAPI(desktop ? EGL_OPENGL_API : EGL_OPENGL_ES_API) == EGL_FALSE) {
        throw std::runtime_error(std::format("EGL does not run {} on this machine.", desktop ? "OpenGL" : "OpenGL ES"));
    }

    // Android draws into native windows too, such as the window of an image reader that a test reads back.
#if defined(__ANDROID__)
    const EGLint surfaceTypes = EGL_PBUFFER_BIT | EGL_WINDOW_BIT;
#else
    const EGLint surfaceTypes = EGL_PBUFFER_BIT;
#endif
    const std::array<EGLint, 17> configAttributes{EGL_SURFACE_TYPE, surfaceTypes, EGL_RENDERABLE_TYPE, desktop ? EGL_OPENGL_BIT : EGL_OPENGL_ES3_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE};
    EGLConfig chosen = nullptr;
    EGLint configs = 0;
    if (eglChooseConfig(made, configAttributes.data(), &chosen, 1, &configs) == EGL_FALSE || configs == 0) {
        throw std::runtime_error("EGL has no configuration with a pixel buffer for the context.");
    }

    config = chosen;

    const std::array<EGLint, 5> surfaceAttributes{EGL_WIDTH, width, EGL_HEIGHT, height, EGL_NONE};
    surface = eglCreatePbufferSurface(made, chosen, surfaceAttributes.data());
    if (surface == EGL_NO_SURFACE) {
        throw std::runtime_error("EGL could not make the pixel buffer of the context.");
    }

    // The attributes of `EGL_KHR_create_context` reach EGL 1.4 too, as on Android, and the OpenGL ES context needs no debug flag for the debug output the device turns on. Each context asks to be lost when the GPU resets, as the contexts of apps do, so a pass that the GPU drops ends as a lost device that the test reports instead of as a target that kept its old pixels, and a reset never leaves the device waiting for a frame the GPU will not finish.
    const std::array<EGLint, 11> desktopAttributes{EGL_CONTEXT_MAJOR_VERSION_KHR, 4, EGL_CONTEXT_MINOR_VERSION_KHR, 3, EGL_CONTEXT_OPENGL_PROFILE_MASK_KHR, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT_KHR, EGL_CONTEXT_FLAGS_KHR, EGL_CONTEXT_OPENGL_DEBUG_BIT_KHR | EGL_CONTEXT_OPENGL_ROBUST_ACCESS_BIT_KHR, EGL_CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY_KHR, EGL_LOSE_CONTEXT_ON_RESET_KHR, EGL_NONE};
    const char* extensions = eglQueryString(made, EGL_EXTENSIONS);
    const bool resets = extensions != nullptr && std::string_view(extensions).find("EGL_EXT_create_context_robustness") != std::string_view::npos;

    // A context of Android asks for the version that the contexts of apps ask for there, since the emulator reports OpenGL ES 3.1 in a context of 3.0 too and refuses the compute shaders and the storage buffers of 3.1 in it.
#if defined(__ANDROID__)
    const platform::android::GlesVersion declared = platform::android::GlesVersion::read();
    const std::array<EGLint, 2> version{declared.major, declared.minor};
#else
    const std::array<EGLint, 2> version{3, 0};
#endif
    const std::array<EGLint, 7> embeddedAttributes{EGL_CONTEXT_MAJOR_VERSION_KHR, version[0], EGL_CONTEXT_MINOR_VERSION_KHR, version[1], resets ? EGL_CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY_EXT : EGL_NONE, EGL_LOSE_CONTEXT_ON_RESET_EXT, EGL_NONE};
    context = eglCreateContext(made, chosen, EGL_NO_CONTEXT, desktop ? desktopAttributes.data() : embeddedAttributes.data());
    if (context == EGL_NO_CONTEXT) {
        eglDestroySurface(made, surface);
        throw std::runtime_error(desktop ? std::string("EGL could not make an OpenGL 4.3 core context.") : std::format("EGL could not make an OpenGL ES {}.{} context.", version[0], version[1]));
    }

    try {
        makeCurrent();
    } catch (...) {
        eglDestroyContext(made, context);
        eglDestroySurface(made, surface);
        throw;
    }
}

OffscreenGlContext::~OffscreenGlContext() {
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    eglDestroyContext(display, context);
    eglDestroySurface(display, surface);
}

void OffscreenGlContext::makeCurrent() {
    check(eglMakeCurrent(display, surface, surface, context) == EGL_TRUE, "make the context current");
}

void OffscreenGlContext::swapBuffers() {
    check(eglSwapBuffers(display, surface) == EGL_TRUE, "swap the pixel buffer of the context");
}

// A pixel buffer shows nothing, so a swap interval changes nothing for it, and the driver of the Adreno 610 refuses one.
void OffscreenGlContext::setSwapInterval(int) {}

void OffscreenGlContext::check(bool succeeded, std::string_view action) {
    if (!succeeded) {
        throw std::runtime_error(std::format("EGL could not {}, with the error 0x{:X}.", action, eglGetError()));
    }
}

void* OffscreenGlContext::getProcAddress(const char* name) {
    return reinterpret_cast<void*>(eglGetProcAddress(name));
}

gpu::Surface OffscreenGlContext::getSurface() {
    return {.kind = gpu::SurfaceKind::Gl, .gl = this, .size = {.width = width, .height = height, .windowWidth = width, .windowHeight = height}};
}

std::unique_ptr<gpu::GlContext> OffscreenGlContext::makeDrawable(int pixelsWide, int pixelsHigh) {
    return std::make_unique<Drawable>(display, config, context, pixelsWide, pixelsHigh);
}

std::unique_ptr<gpu::GlContext> OffscreenGlContext::makeWindowDrawable(void* window) {
    return std::make_unique<Drawable>(display, config, context, reinterpret_cast<EGLNativeWindowType>(window));
}

} // namespace haylen::test
