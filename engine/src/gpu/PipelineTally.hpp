#pragma once

#include <atomic>
#include <cstdint>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// Counts the pipelines that a device makes on the frame thread and on the workers that compile for it: those that the driver compiled and those that it took from what an earlier run kept.
class PipelineTally final {
  public:
    void record(bool restored) noexcept {
        (restored ? restoredCount : compiledCount).fetch_add(1, std::memory_order_relaxed);
    }

    [[nodiscard]] Device::PipelineCounts getCounts() const noexcept {
        return {.compiled = compiledCount.load(std::memory_order_relaxed), .restored = restoredCount.load(std::memory_order_relaxed)};
    }

  private:
    std::atomic<std::uint64_t> compiledCount = 0;
    std::atomic<std::uint64_t> restoredCount = 0;
};

} // namespace haylen::gpu
