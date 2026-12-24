#pragma once

#include <cstdint>

#include "haylen/gpu/WindowTransactionsClient.hpp"

namespace haylen::gpu {

// The transactions of the window that the platform hands a device whose swapchain joins none, such as the swapchain of Vulkan on Android. A frame that presents with the window draws into a buffer of the device, which the platform shows over the surface of the window in the same transaction that moves the native views of the frame, and the next frame that presents through the swapchain hides it again in the frame that the swapchain shows. The device calls it on the frame thread, and the platform tells the listener from any thread.
class WindowTransactions {
  public:
    // The color space of the colors of a frame.
    using ColorSpace = WindowTransactionsClient::ColorSpace;

    // A frame that a buffer holds: the id that the device gives the buffer, the buffer of the platform, such as an `AHardwareBuffer` on Android, the file descriptor of the fence that signals once the GPU drew it, which the platform takes, the quarter turns of the buffer from the window, as `SurfaceTurn` describes, its size before the turn, the color space of its colors and whether its pixels are opaque.
    struct Frame {
        std::uint32_t id = 0;
        void* buffer = nullptr;
        int fence = -1;
        int turns = 0;
        int width = 0;
        int height = 0;
        ColorSpace colorSpace = ColorSpace::Srgb;
        bool opaque = true;
    };

    // Hears what the window did with the buffers, from any thread.
    class Listener {
      public:
        Listener() = default;
        Listener(const Listener&) = delete;
        Listener& operator=(const Listener&) = delete;
        virtual ~Listener() = default;

        // The window no longer shows the buffer of the id once the fence signals, whose file descriptor the listener takes, and which is -1 for a buffer that is free at once.
        virtual void released(std::uint32_t id, int fence) noexcept = 0;

        // The window showed the last frame that it took, so the device may hand it another one.
        virtual void committed() noexcept = 0;
    };

    WindowTransactions() = default;
    WindowTransactions(const WindowTransactions&) = delete;
    WindowTransactions& operator=(const WindowTransactions&) = delete;
    virtual ~WindowTransactions() = default;

    // Whether the window takes frames now, which needs a version of the system that offers the transactions and a window that shows the app.
    [[nodiscard]] virtual bool isAvailable() const = 0;

    // Sets the listener of the buffers, or none.
    virtual void listen(Listener* value) noexcept = 0;

    // Whether the window showed the last frame that it took, so another one may follow.
    [[nodiscard]] virtual bool isCommitted() const noexcept = 0;

    // Shows the frame with the native views of the frame that records.
    virtual void present(const Frame& frame) = 0;

    // Readies the next frame of the swapchain, which hides the frame that the window shows over it in the transaction that shows that frame. It returns false while the window has not shown the last frame that it took, and the frame then presents with the window too, so the order of the frames holds.
    [[nodiscard]] virtual bool preparePlainPresent() = 0;
};

} // namespace haylen::gpu
