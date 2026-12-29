#pragma once

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>

namespace haylen::gpu::metal {

// Tells the frame thread which frames the GPU finished, from the completion handlers of their command buffers. After the GPU hung, Metal can leave a command buffer scheduled for good, without an error and without a call of its handler, while a new queue works at once, so every wait for a frame has the bound of `GpuWait`.
class FrameFence final {
  public:
    // Notes the frame as finished, from any thread, with every frame before it, since the command buffers of a queue finish in their order.
    void finish(std::uint64_t frame);

    [[nodiscard]] std::uint64_t getFinished() const;

    // Waits until the GPU finished the frame, and gives whether it did. A GPU that went silent once is waited for no more. A capture of its frames may take as long as it needs.
    [[nodiscard]] bool wait(std::uint64_t frame);

  private:
    [[nodiscard]] static bool isCapturing();

    mutable std::mutex mutex;
    std::condition_variable changed;
    std::uint64_t finished = 0;
    bool silent = false;
};

} // namespace haylen::gpu::metal
