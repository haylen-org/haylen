#pragma once

#include <cstddef>

namespace haylen::graphics {

// Counts what the app queued for the GPU and no frame of the GPU took yet: the passes over images, the dispatches and the copies of buffers, and the bytes of the writes into buffers and of those of plugins into images. A frame of the GPU takes the queue in every update, whether the frame draws or not, besides the background of a system that suspends apps, which holds the queue until the app comes back, so the queue has a bound there.
class QueuedWork final {
  public:
    // The calls of one step, sort or other work of several passes, which the queue takes whole or refuses before the first of them.
    class Batch final {
      public:
        // Throws `std::runtime_error` once the held queue reached its bound.
        explicit Batch(QueuedWork& owner);
        ~Batch();

        Batch(const Batch&) = delete;
        Batch& operator=(const Batch&) = delete;

      private:
        QueuedWork& work;
    };

    // The passes and the bytes of writes that a held queue takes before it refuses more.
    static constexpr std::size_t kMaxHeldPasses = 1024;
    static constexpr std::size_t kMaxHeldBytes = std::size_t{16} * 1024 * 1024;

    void setHeld(bool value) noexcept {
        held = value;
    }
    [[nodiscard]] bool isHeld() const noexcept {
        return held;
    }

    // Adds a pass, a dispatch or a copy, or a write of that many bytes. Throws `std::runtime_error` once the held queue reached its bound, besides inside a batch.
    void addPass();
    void addWrite(std::size_t size);

    [[nodiscard]] bool isEmpty() const noexcept {
        return passes == 0 && bytes == 0;
    }

    // Forgets what a frame of the GPU took.
    void clear() noexcept;

  private:
    void requireRoom() const;

    std::size_t passes = 0;
    std::size_t bytes = 0;
    int batches = 0;
    bool held = false;
};

} // namespace haylen::graphics
