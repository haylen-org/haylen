#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "gpu/opengl/Context.hpp"
#include "haylen/gpu/FrameFormat.hpp"

namespace haylen::gpu::opengl {

// The buffers of the platform, such as the `AHardwareBuffer` of Android, with the native fences of EGL: those that the compositor of the window shows, into which the device draws the frames that present with the transactions of the window through an image of EGL that becomes a renderbuffer of OpenGL ES, the fences telling the compositor when the GPU drew a buffer and the GPU when the compositor let go of it, and those of the video frames of producers, whose image of EGL becomes a texture that programs sample. A platform or a driver without them supports none, so the device draws every frame into the default framebuffer of the window and imports no video frame.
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

    // Makes an image of EGL over a buffer of the platform that a producer outside the device made, of the size and the format of its frame, which holds a reference of the buffer until it is destroyed, and makes the GPU wait for a copy of the fence of the producer, unless it is -1, before it runs the commands after it. Returns nothing on a platform without such buffers. Throws `std::runtime_error` for a buffer that holds no such frame and when the driver refuses the buffer or the fence.
    [[nodiscard]] std::optional<void*> importFrame(std::uint64_t handle, int width, int height, FrameFormat format, int fence);

    // Gives the texture that the device bound to the target, `Gl::kTexture2d` for colors or `Gl::kTextureExternal` for video, the pixels of the image of a frame. Throws `std::runtime_error` when the driver samples no such image.
    void bindFrame(Gl::Enum target, void* image);

    // Destroys the image of a frame, whose texture the device deletes.
    void destroyFrame(void* image) noexcept;

    // Closes the file descriptor of a fence that the compositor handed over.
    static void closeFence(int fence) noexcept;

  private:
    struct Functions;

    std::unique_ptr<Functions> functions;
};

} // namespace haylen::gpu::opengl
