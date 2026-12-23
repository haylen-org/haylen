#pragma once

#include <atomic>
#include <string>
#include <string_view>
#include <thread>

namespace haylen::core {

// The thread that runs the frames of the process, which owns the nodes of the scenes and the objects of the GPU. Every engine names the thread that makes it, and what belongs to that thread asks here before it changes, so a change from another thread fails with a sentence before it touches anything. While no engine named a thread, such as in a tool that builds a tree of nodes alone, every thread passes.
class FrameThread final {
  public:
    // Names the thread of the frames, or none for an empty id.
    static void set(std::thread::id value) noexcept {
        thread.store(value, std::memory_order_relaxed);
    }

    // Whether the calling thread runs the frames, or no thread is named.
    [[nodiscard]] static bool isCurrent() noexcept {
        const std::thread::id frame = thread.load(std::memory_order_relaxed);
        return frame == std::this_thread::get_id() || frame == std::thread::id();
    }

    // Throws `std::logic_error` for a call from another thread, with what the call changes at the start of its sentence, such as `The nodes of a scene change`.
    static void check(std::string_view change) {
        if (!isCurrent()) {
            refuse(change);
        }
    }

    // The sentence of a refused change, for a caller that reports it another way.
    [[nodiscard]] static std::string describeRefusal(std::string_view change);

  private:
    [[noreturn]] static void refuse(std::string_view change);

    inline static std::atomic<std::thread::id> thread{};
};

} // namespace haylen::core
