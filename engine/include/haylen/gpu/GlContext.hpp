#pragma once

#include <string>

#include "haylen/gpu/NativeHandles.hpp"

namespace haylen::gpu {

// The context of OpenGL, OpenGL ES or WebGL2 that the platform creates with the window, since the pixel format of such a window is chosen before it opens. The devices of those APIs draw through it.
class GlContext {
  public:
    GlContext() = default;
    GlContext(const GlContext&) = delete;
    GlContext& operator=(const GlContext&) = delete;
    virtual ~GlContext() = default;

    virtual void makeCurrent() = 0;
    virtual void swapBuffers() = 0;
    virtual void setSwapInterval(int value) = 0;
    [[nodiscard]] virtual void* getProcAddress(const char* name) = 0;

    // Counts the losses of the context that the platform heard of. A context that its platform restores after a loss, such as the WebGL2 context of a canvas, keeps none of the objects made before it, so a device tells by the count whether its objects are gone. A context that never comes back after a loss, such as an EGL context of Android, counts that loss too, and the platform makes another one.
    [[nodiscard]] virtual int getLossCount() const noexcept {
        return 0;
    }

    // Shows the colors that the drawables of the context hold as encoded colors of Display P3 from the next frame, and returns the sentence that says why the platform cannot, which leaves them in sRGB, or an empty text where it does. A context whose platform makes no drawable of Display P3 keeps this answer.
    [[nodiscard]] virtual std::string showDisplayP3() {
        return "The OpenGL context of this platform makes no drawable of Display P3, so its windows show the colors of sRGB.";
    }

    // The handles of the window system of the context, which a runtime that draws with the same context takes, such as the XR runtime of the system, with the fields of the graphics APIs left empty. A context whose platform hands it to no runtime, such as the WebGL2 context of a page, keeps this answer of the window system `none`.
    [[nodiscard]] virtual NativeHandles getNativeHandles() const {
        return {};
    }
};

} // namespace haylen::gpu
