#pragma once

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
};

} // namespace haylen::gpu
