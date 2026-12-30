#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <memory>
#include <vector>

#include "haylen/core/SerialQueue.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::graphics {

// The queues on which the pipelines of the background compile where the graphics API compiles them on the thread that makes them, as many side by side as the device carries. Every queue runs on the workers of the task pool, one compilation at a time.
class PipelineQueues final {
  public:
    explicit PipelineQueues(core::JobSystem& workers);

    // How many pipelines compile side by side on a device with the memory in bytes, which is 0 where the system does not tell it, and so many workers. Half of the workers stay free for the other work of a frame, and a device with little memory compiles one at a time, since a large program takes dozens of megabytes while it compiles.
    [[nodiscard]] static constexpr std::size_t countAtOnce(std::uint64_t memory, std::size_t workers) noexcept {
        const bool small = memory > 0 && memory <= kSmallMemory;
        return small ? 1 : std::clamp<std::size_t>(workers / 2, 1, kMostAtOnce);
    }

    // Spreads the pipelines that come over so many queues.
    void setCount(std::size_t count);

    // The queue that the next pipeline takes: the first one that runs nothing, or else the one after the queue that the last pipeline took.
    [[nodiscard]] core::SerialQueue& getNext() noexcept;

    // Returns once every pipeline compiled, with the first failure of each queue that nobody heard.
    [[nodiscard]] std::vector<std::exception_ptr> drain();

  private:
    static constexpr std::size_t kMostAtOnce = 4;
    // Devices sold with 2 GB report a little less.
    static constexpr std::uint64_t kSmallMemory = 2ULL << 30U;

    core::JobSystem& jobs;
    std::vector<std::unique_ptr<core::SerialQueue>> queues;
    std::size_t used = 1;
    std::size_t last = 0;
};

} // namespace haylen::graphics
