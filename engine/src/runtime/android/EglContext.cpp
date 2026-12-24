#include "runtime/android/EglContext.hpp"

#include <EGL/eglext.h>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Log.hpp"
#include "runtime/android/GlesVersion.hpp"

namespace haylen::platform::android {

EglContext::EglContext(int sampleCount, bool validation) : display(eglGetDisplay(EGL_DEFAULT_DISPLAY)) {
    if (display == EGL_NO_DISPLAY || eglInitialize(display, nullptr, nullptr) == EGL_FALSE) {
        throw std::runtime_error("EGL found no display to draw OpenGL ES on.");
    }

    // EGL offers only configurations with at least the samples it is asked for, so a count that the GPU lacks gives way to the next one that it has.
    config = chooseConfig(sampleCount);
    for (int fewer = sampleCount / 2; config == nullptr && fewer >= 1; fewer /= 2) {
        config = chooseConfig(fewer);
    }

    if (config == nullptr) {
        eglTerminate(display);
        throw std::runtime_error("EGL offers no configuration of OpenGL ES 3 with 8 bits of red, green and blue and a depth and stencil buffer.");
    }

    // Devices that predate OpenGL ES 3 declare an older version, and an app still asks for 3.0 there.
    const GlesVersion declared = GlesVersion::read();
    const GlesVersion version = declared.major >= 3 ? declared : GlesVersion{};
    const std::vector<EGLint> attributes = describeContext(version, validation);
    context = eglCreateContext(display, config, EGL_NO_CONTEXT, attributes.data());
    if (context == EGL_NO_CONTEXT) {
        eglTerminate(display);
        throw std::runtime_error("EGL could not create a context of OpenGL ES " + std::to_string(version.major) + "." + std::to_string(version.minor) + ".");
    }

    makeCurrent();
    if (getSampleCount() < sampleCount) {
        core::Log::info("The window asks for {} samples in each pixel, and EGL draws it with {}.", sampleCount, getSampleCount());
    }
}

int EglContext::getSampleCount() const {
    return std::max(readAttribute(config, EGL_SAMPLES), 1);
}

// A window surface of EGL on another window, which the context of the activity draws into while it is current on it.
class EglContext::Drawable final : public gpu::GlContext {
  public:
    Drawable(EGLDisplay owner, EGLConfig windowConfig, EGLContext shared, ANativeWindow& window, const EGLint* attributes) : display(owner), context(shared), surface(eglCreateWindowSurface(owner, windowConfig, &window, attributes)) {
        if (surface == EGL_NO_SURFACE) {
            throw std::runtime_error("EGL could not make a surface of the window of the output.");
        }
    }

    Drawable(const Drawable&) = delete;
    Drawable& operator=(const Drawable&) = delete;

    ~Drawable() override {
        eglDestroySurface(display, surface);
    }

    void makeCurrent() override {
        if (eglMakeCurrent(display, surface, surface, context) == EGL_FALSE) {
            throw std::runtime_error("EGL could not make the context of OpenGL ES current on the window of the output.");
        }
    }

    void swapBuffers() override {
        eglSwapBuffers(display, surface);
    }

    void setSwapInterval(int value) override {
        eglSwapInterval(display, value);
    }

    void* getProcAddress(const char* name) override {
        return reinterpret_cast<void*>(eglGetProcAddress(name));
    }

  private:
    EGLDisplay display;
    EGLContext context;
    EGLSurface surface;
};

EglContext::~EglContext() {
    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);

    if (surface != EGL_NO_SURFACE) {
        eglDestroySurface(display, surface);
    }

    eglDestroyContext(display, context);
    eglTerminate(display);
}

void EglContext::makeCurrent() {
    if (eglMakeCurrent(display, surface, surface, context) == EGL_TRUE) {
        return;
    }

    lost = eglGetError() == EGL_CONTEXT_LOST;
    throw std::runtime_error("EGL could not make the context of OpenGL ES current.");
}

void EglContext::swapBuffers() {
    if (surface != EGL_NO_SURFACE && eglSwapBuffers(display, surface) == EGL_FALSE && eglGetError() == EGL_CONTEXT_LOST) {
        lost = true;
    }
}

void EglContext::setSwapInterval(int value) {
    eglSwapInterval(display, value);
}

void* EglContext::getProcAddress(const char* name) {
    return reinterpret_cast<void*>(eglGetProcAddress(name));
}

void EglContext::attachWindow(ANativeWindow& window) {
    if (attached == &window) {
        return;
    }

    releaseWindow();
    const std::array<EGLint, 3> attributes = getSurfaceAttributes();
    surface = eglCreateWindowSurface(display, config, &window, attributes.data());
    if (surface == EGL_NO_SURFACE) {
        throw std::runtime_error("EGL could not make a surface of the window of the activity.");
    }

    attached = &window;
    makeCurrent();
}

std::unique_ptr<gpu::GlContext> EglContext::makeDrawable(ANativeWindow& window) const {
    const std::array<EGLint, 3> attributes = getSurfaceAttributes();
    return std::make_unique<Drawable>(display, config, context, window, attributes.data());
}

// The surfaces of Display P3 take the values that the device writes as encoded colors of that space, which the passthrough color space of EGL leaves as they are, and the window that the context draws into takes a new surface of that space at once.
std::string EglContext::showDisplayP3() {
    if (!hasExtension("EGL_KHR_gl_colorspace") || !hasExtension("EGL_EXT_gl_colorspace_display_p3_passthrough")) {
        return "The EGL of this device makes no surface of Display P3, so the windows of OpenGL ES show the colors of sRGB.";
    }

    displayP3 = true;
    if (attached != nullptr) {
        ANativeWindow& window = *attached;
        releaseWindow();
        attachWindow(window);
    }

    return {};
}

std::array<EGLint, 3> EglContext::getSurfaceAttributes() const noexcept {
    if (displayP3) {
        return {EGL_GL_COLORSPACE_KHR, EGL_GL_COLORSPACE_DISPLAY_P3_PASSTHROUGH_EXT, EGL_NONE};
    }

    return {EGL_NONE, EGL_NONE, EGL_NONE};
}

// The context stays current on no surface, which EGL_KHR_surfaceless_context of every device with OpenGL ES 3 allows.
void EglContext::releaseWindow() noexcept {
    if (surface == EGL_NO_SURFACE) {
        return;
    }

    eglMakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, context);
    eglDestroySurface(display, surface);
    surface = EGL_NO_SURFACE;
    attached = nullptr;
}

// A robust context loses itself on a reset of the GPU, which the device of OpenGL ES then reports as lost, where EGL can make one.
std::vector<EGLint> EglContext::describeContext(const GlesVersion& version, bool validation) const {
    std::vector<EGLint> attributes{EGL_CONTEXT_MAJOR_VERSION_KHR, version.major, EGL_CONTEXT_MINOR_VERSION_KHR, version.minor};
    if (hasExtension("EGL_EXT_create_context_robustness")) {
        attributes.insert(attributes.end(), {EGL_CONTEXT_OPENGL_RESET_NOTIFICATION_STRATEGY_EXT, EGL_LOSE_CONTEXT_ON_RESET_EXT});
    }

    if (validation && hasExtension("EGL_KHR_create_context")) {
        attributes.insert(attributes.end(), {EGL_CONTEXT_FLAGS_KHR, EGL_CONTEXT_OPENGL_DEBUG_BIT_KHR});
    }

    attributes.push_back(EGL_NONE);
    return attributes;
}

// The first configuration that EGL offers may carry more bits than asked for, so the one with exactly the asked sizes wins.
EGLConfig EglContext::chooseConfig(int sampleCount) const {
    const EGLint samples = sampleCount > 1 ? sampleCount : 0;
    const std::array<EGLint, 21> attributes{
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_RENDERABLE_TYPE, EGL_OPENGL_ES3_BIT_KHR, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_SAMPLE_BUFFERS, samples > 0 ? 1 : 0, EGL_SAMPLES, samples, EGL_NONE,
    };
    EGLint available = 0;
    if (eglChooseConfig(display, attributes.data(), nullptr, 0, &available) == EGL_FALSE || available <= 0) {
        return nullptr;
    }

    std::vector<EGLConfig> configs(static_cast<std::size_t>(available));
    eglChooseConfig(display, attributes.data(), configs.data(), available, &available);
    configs.resize(static_cast<std::size_t>(std::max(available, 0)));

    const auto found = std::ranges::find_if(configs, [this, samples](EGLConfig candidate) { return isExact(candidate, samples); });
    if (found != configs.end()) {
        return *found;
    }

    return configs.empty() ? nullptr : configs.front();
}

bool EglContext::isExact(EGLConfig candidate, EGLint samples) const {
    return readAttribute(candidate, EGL_RED_SIZE) == 8 && readAttribute(candidate, EGL_GREEN_SIZE) == 8 && readAttribute(candidate, EGL_BLUE_SIZE) == 8 && readAttribute(candidate, EGL_ALPHA_SIZE) == 0 && readAttribute(candidate, EGL_DEPTH_SIZE) == 24 && readAttribute(candidate, EGL_STENCIL_SIZE) == 8 && readAttribute(candidate, EGL_SAMPLES) == samples;
}

EGLint EglContext::readAttribute(EGLConfig candidate, EGLint attribute) const {
    EGLint value = -1;
    eglGetConfigAttrib(display, candidate, attribute, &value);
    return value;
}

bool EglContext::hasExtension(const char* name) const {
    const char* extensions = eglQueryString(display, EGL_EXTENSIONS);
    if (extensions == nullptr) {
        return false;
    }

    const std::string_view list(extensions);
    const std::string_view wanted(name);
    for (std::size_t start = 0; start < list.size();) {
        const std::size_t end = std::min(list.find(' ', start), list.size());
        if (list.substr(start, end - start) == wanted) {
            return true;
        }

        start = end + 1;
    }

    return false;
}

gpu::NativeHandles EglContext::getNativeHandles() const {
    return {.windowing = gpu::Windowing::Egl, .display = reinterpret_cast<std::uintptr_t>(display), .config = reinterpret_cast<std::uintptr_t>(config), .context = reinterpret_cast<std::uintptr_t>(context)};
}

} // namespace haylen::platform::android
