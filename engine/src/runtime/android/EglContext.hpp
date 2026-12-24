#pragma once

#include <EGL/egl.h>
#include <android/native_window.h>

#include <array>
#include <memory>
#include <string>
#include <vector>

#include "haylen/gpu/GlContext.hpp"
#include "haylen/gpu/Surface.hpp"
#include "runtime/android/GlesVersion.hpp"

namespace haylen::platform::android {

// The EGL context of OpenGL ES that an Android activity draws through, which lasts while the activity lives. It asks for the newest version of OpenGL ES that the device declares, since an emulator creates a context of exactly the version an app asks for. Its window surface comes and goes with the window of the activity, and without one the context stays current on no surface, so the ticks of a paused app still create and release the objects of the GPU. It runs on the frame thread.
class EglContext final : public gpu::GlContext {
  public:
    // Opens the display and creates the context for windows of the sample count, with a depth and stencil buffer, robust where EGL can make it so, and with debug output when `validation` asks for it. Throws `std::runtime_error` with a clear sentence when EGL cannot.
    EglContext(int sampleCount, bool validation);
    ~EglContext() override;

    // The samples of the windows that the context draws into, fewer than the ones asked for where EGL offers no more.
    [[nodiscard]] int getSampleCount() const;

    void makeCurrent() override;
    void swapBuffers() override;
    void setSwapInterval(int value) override;
    [[nodiscard]] void* getProcAddress(const char* name) override;
    [[nodiscard]] std::string showDisplayP3() override;
    [[nodiscard]] gpu::NativeHandles getNativeHandles() const override;

    // Draws into the window from now on, which it may already do. Throws `std::runtime_error` when EGL cannot make a surface of it.
    void attachWindow(ANativeWindow& window);

    // Lets go of the window, whose objects the context keeps.
    void releaseWindow() noexcept;

    // Another window that the context draws into once the device makes it current, such as the surface of an output on another display, with the configuration of the window of the activity. Throws `std::runtime_error` when EGL cannot make a surface of it.
    [[nodiscard]] std::unique_ptr<gpu::GlContext> makeDrawable(ANativeWindow& window) const;

    // Whether the GPU lost the context, such as after a reset of the driver, after which a new context replaces it.
    [[nodiscard]] bool isLost() const noexcept {
        return lost;
    }

    // Counts the one loss of the context, which never comes back, so the device that draws through it reports itself lost.
    [[nodiscard]] int getLossCount() const noexcept override {
        return lost ? 1 : 0;
    }

  private:
    class Drawable;

    [[nodiscard]] std::vector<EGLint> describeContext(const GlesVersion& version, bool validation) const;
    [[nodiscard]] EGLConfig chooseConfig(int sampleCount) const;
    [[nodiscard]] bool isExact(EGLConfig candidate, EGLint samples) const;
    [[nodiscard]] EGLint readAttribute(EGLConfig candidate, EGLint attribute) const;
    [[nodiscard]] bool hasExtension(const char* name) const;
    [[nodiscard]] std::array<EGLint, 3> getSurfaceAttributes() const noexcept;

    EGLDisplay display = EGL_NO_DISPLAY;
    EGLConfig config = nullptr;
    EGLContext context = EGL_NO_CONTEXT;
    EGLSurface surface = EGL_NO_SURFACE;
    ANativeWindow* attached = nullptr;
    bool displayP3 = false;
    bool lost = false;
};

} // namespace haylen::platform::android
