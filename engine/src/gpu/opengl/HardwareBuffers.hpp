#pragma once

#include <memory>

#include "gpu/opengl/Context.hpp"

namespace haylen::gpu::opengl {

// The buffers of the platform that the compositor of the window shows, into which the device draws the frames that present with the transactions of the window, such as the `AHardwareBuffer` of Android, whose image of EGL becomes a renderbuffer of OpenGL ES, with the native fences of EGL that tell the compositor when the GPU drew a buffer and the GPU when the compositor let go of it. A platform or a driver without them supports none, so the device draws every frame into the default framebuffer of the window.
class HardwareBuffers final {
  public:
    // A renderbuffer of OpenGL in the memory of a buffer of the platform.
    struct Buffer {
        void* buffer = nullptr;
        void* image = nullptr;
        Gl::Uint renderbuffer = 0;
    };

    explicit HardwareBuffers(Context& owner);
    ~HardwareBuffers();

    HardwareBuffers(const HardwareBuffers&) = delete;
    HardwareBuffers& operator=(const HardwareBuffers&) = delete;

    // Whether the context draws into such buffers and hands their fences to the compositor.
    [[nodiscard]] bool isSupported() const noexcept;

    // Makes a renderbuffer of 8-bit colors in a buffer of the size. Throws `std::runtime_error` when the platform or the driver refuses the buffer.
    [[nodiscard]] Buffer make(int width, int height);

    // Deletes the renderbuffer and lets go of its buffer, which the compositor keeps while it still shows it.
    void destroy(const Buffer& buffer) noexcept;

    // Gives the file descriptor of a fence that signals once the GPU ran every command before it, which the caller owns. Throws `std::runtime_error` when the driver gives none.
    [[nodiscard]] int makeFence();

    // Makes the GPU wait for the fence before it runs the commands after it, and takes the file descriptor of the fence. Throws `std::runtime_error` when the driver refuses the fence.
    void waitFence(int fence);

    // Closes the file descriptor of a fence that the compositor handed over.
    static void closeFence(int fence) noexcept;

  private:
    struct Functions;

    std::unique_ptr<Functions> functions;
};

} // namespace haylen::gpu::opengl
