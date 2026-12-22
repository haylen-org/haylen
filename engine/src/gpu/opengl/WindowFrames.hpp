#pragma once

#include <cstdint>
#include <vector>

#include "gpu/WindowBuffers.hpp"
#include "gpu/opengl/Context.hpp"
#include "gpu/opengl/HardwareBuffers.hpp"
#include "haylen/gpu/WindowTransactions.hpp"

namespace haylen::gpu::opengl {

// The frames of a window that present with its transactions: a few renderbuffers in buffers of the platform that the device draws the frames that move native views into in place of the default framebuffer of the window, which it makes the first time a frame needs them, so an app that moves no native view keeps no such memory. Each buffer has a framebuffer with the depth and stencil that the frames share, a window of several samples draws into a multisampled framebuffer that resolves into the buffer as the frame presents, and the GPU waits until the window let go of a buffer before it draws into it, as `WindowBuffers` follows.
class WindowFrames final {
  public:
    // A window that keeps every buffer for a second leaves the frame without one, as a swapchain that keeps every image does.
    static constexpr std::uint64_t kAcquireTimeout = 1'000'000'000;

    // The buffers of the frames: the size and the samples of the drawable of the window, the color space of its colors and whether the window is transparent.
    struct Settings {
        int width = 0;
        int height = 0;
        int samples = 1;
        WindowTransactions::ColorSpace colorSpace = WindowTransactions::ColorSpace::Srgb;
        bool transparent = false;
    };

    WindowFrames(Context& owner, WindowTransactions& transactions);
    ~WindowFrames();

    WindowFrames(const WindowFrames&) = delete;
    WindowFrames& operator=(const WindowFrames&) = delete;

    // Takes the settings of the buffers and destroys the buffers of the settings before.
    void configure(const Settings& settings);

    // Makes the buffers for the settings when they do not exist, and gives whether they do. Throws `std::runtime_error` when the platform or the driver refuses a buffer.
    [[nodiscard]] bool makeBuffers();

    // Destroys the buffers, which the compositor keeps while it still shows one.
    void destroyBuffers() noexcept;

    // Whether the window takes a frame now from a context that draws into buffers of the platform.
    [[nodiscard]] bool isAvailable() const {
        return hardware.isSupported() && buffers.getWindow().isAvailable();
    }

    [[nodiscard]] WindowTransactions& getWindow() const noexcept {
        return buffers.getWindow();
    }

    // Takes a buffer that the window let go of, once the window showed the frame before, waiting at most `timeout` nanoseconds, and gives false when none came that long. The commands after it run once the window let go of the buffer. Throws `std::runtime_error` when the driver refuses the fence of the window.
    [[nodiscard]] bool acquire(std::uint64_t timeout, std::uint32_t& index);

    // Gives back the buffer of a frame that presented nothing.
    void abandon(std::uint32_t index) noexcept {
        buffers.abandon(index);
    }

    // The framebuffer that the passes of the frame draw into.
    [[nodiscard]] Gl::Uint getFramebuffer(std::uint32_t index) const noexcept {
        return multisampled != 0 ? multisampled : targets[index].framebuffer;
    }

    // Hands the window the buffer that the frame drew, with the fence that signals once the GPU drew it. Throws `std::runtime_error` when the driver gives no fence.
    void present(std::uint32_t index);

  private:
    struct Target {
        HardwareBuffers::Buffer made;
        Gl::Uint framebuffer = 0;
    };

    [[nodiscard]] Gl::Uint makeRenderbuffer(Gl::Enum format) const;
    [[nodiscard]] Gl::Uint makeFramebuffer(Gl::Uint color, bool withDepth) const;
    void deleteFramebuffer(Gl::Uint& framebuffer) const noexcept;
    void deleteRenderbuffer(Gl::Uint& renderbuffer) const noexcept;

    Context& context;
    Gl& gl;
    StateCache& state;
    HardwareBuffers hardware;
    WindowBuffers buffers;
    std::vector<Target> targets;
    Gl::Uint depthStencil = 0;
    Gl::Uint multisampledColor = 0;
    Gl::Uint multisampled = 0;
    Settings current;
};

} // namespace haylen::gpu::opengl
