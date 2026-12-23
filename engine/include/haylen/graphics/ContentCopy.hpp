#pragma once

#include <cstddef>
#include <memory>
#include <mutex>
#include <span>
#include <vector>

#include "haylen/debug/ObjectCounter.hpp"
#include "haylen/debug/TrackedObject.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

// The bytes that an object of the GPU device holds, in parts such as the levels of an image, which come back from here once another device replaced a lost one. `Device::copyContent` makes one. A copy starts as the bytes it was given, which a job of the task pool then compresses, and the debug statistics count the memory it holds.
class ContentCopy final {
  public:
    ContentCopy(std::span<const std::span<const std::byte>> parts, core::JobSystem& jobs);

    // The parts one after another as they were given.
    [[nodiscard]] std::vector<std::byte> read() const;

  private:
    // What the copy shares with the job that compresses it, which either of them may outlive. The lock covers the bytes, which the job replaces.
    struct State {
        static debug::ObjectCounter& counter;

        void compress();

        std::mutex mutex;
        std::vector<std::byte> bytes;
        std::size_t plainSize = 0;
        bool compressed = false;
        debug::TrackedObject tracked{counter};
    };

    // The fastest level, since a copy is read once in the life of an app or never.
    static constexpr int kLevel = 1;

    // A smaller copy, such as the corners of a quad, saves nothing worth a job.
    static constexpr std::size_t kSmallestCompressed = 4096;

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics
