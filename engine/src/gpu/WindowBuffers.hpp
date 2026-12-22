#pragma once

#include <array>
#include <condition_variable>
#include <cstdint>
#include <mutex>

#include "haylen/gpu/WindowTransactions.hpp"

namespace haylen::gpu {

// The buffers that a device draws the frames that present with the transactions of a window into, as the window takes them and lets them go: which buffers are free, the fence with which the window let go of each one, and the generation of the buffers, which the ids of the frames carry, so the window letting go of a buffer that a new size replaced frees none of the buffers of the new size. The window holds the buffer that it shows until the next frame replaces it, and takes a frame only once it showed the one before, so no frame overwrites another before the window showed it. The window tells what it let go of from another thread, so every member locks.
class WindowBuffers final : public WindowTransactions::Listener {
  public:
    static constexpr std::uint32_t kCount = 3;

    // Closes the file descriptor of a fence of the platform that the window handed over.
    using CloseFence = void (*)(int fence) noexcept;

    WindowBuffers(WindowTransactions& transactions, CloseFence close);
    ~WindowBuffers() override;

    WindowBuffers(const WindowBuffers&) = delete;
    WindowBuffers& operator=(const WindowBuffers&) = delete;

    [[nodiscard]] WindowTransactions& getWindow() const noexcept {
        return window;
    }

    // Starts a generation of `kCount` free buffers, which the device made, and forgets the fences of the generation before.
    void start() noexcept;

    // Ends the buffers, which the device destroys, so the window letting go of them frees nothing.
    void end() noexcept;

    // Takes a buffer that the window let go of, once the window showed the frame before, waiting at most `timeout` nanoseconds, and gives false when none came that long.
    [[nodiscard]] bool acquire(std::uint64_t timeout, std::uint32_t& index);

    // Gives back the buffer of a frame that drew nothing.
    void abandon(std::uint32_t index) noexcept;

    // The fence with which the window let go of the buffer, which the caller owns from then on, or -1 when the window handed none.
    [[nodiscard]] int takeFence(std::uint32_t index) noexcept;

    // The id of the frame that the buffer holds, with the generation of the buffers.
    [[nodiscard]] std::uint32_t getId(std::uint32_t index) const noexcept;

    void released(std::uint32_t id, int fence) noexcept override;
    void committed() noexcept override;

  private:
    struct Buffer {
        int fence = -1;
        bool free = false;
    };

    void forgetFences() noexcept;

    WindowTransactions& window;
    CloseFence closeFence;
    std::array<Buffer, kCount> buffers{};
    std::uint32_t generation = 0;
    bool started = false;
    mutable std::mutex lock;
    std::condition_variable changed;
};

} // namespace haylen::gpu
