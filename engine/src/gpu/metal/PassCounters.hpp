#pragma once

#import <Metal/Metal.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "gpu/PassTimes.hpp"

namespace haylen::gpu::metal {

// The time the GPU takes for each pass while the engine asks for it, from the timestamps that the GPU samples at the start and the end of the encoder of every pass into a buffer of the frame in flight. A swapchain pass that continues in the encoder of the one before it takes no timestamps, so its time counts there.
class PassCounters final {
  public:
    // Returns null for a GPU that samples no timestamps between the stages of a pass, as the simulators and the GPUs outside the Apple families do. Throws `std::runtime_error` when the GPU has no memory for the samples.
    [[nodiscard]] static std::unique_ptr<PassCounters> make(id<MTLDevice> device, std::size_t frames);

    [[nodiscard]] static bool isSupported(id<MTLDevice> device);

    void setEnabled(bool value) noexcept {
        times.setEnabled(value);
    }

    [[nodiscard]] std::span<const Device::PassTime> getTimes() const noexcept {
        return times.getTimes();
    }

    // Opens the frame with the number in the slot, whose last frame the GPU finished, with the times of that frame unless it failed.
    void beginFrame(std::size_t slot, std::uint64_t frame, bool failed);

    // Samples the pass of the frame of the slot, or nothing in a frame that is not measured.
    void measure(MTLRenderPassDescriptor* pass, std::size_t slot, std::string_view label);
    void measure(MTLComputePassDescriptor* pass, std::size_t slot, std::string_view label);

  private:
    PassCounters(id<MTLDevice> metal, std::size_t frames);

    [[nodiscard]] static id<MTLCounterSet> findTimestamps(id<MTLDevice> device);
    [[nodiscard]] std::uint64_t toNanoseconds(std::uint64_t timestamp, double tick) const noexcept;
    void collect(std::size_t slot);

    id<MTLDevice> device = nil;
    NSMutableArray<id<MTLCounterSampleBuffer>>* samples = nil;
    PassTimes times;

    // The clocks of the CPU, in nanoseconds, and of the GPU, in ticks of its own, when the device started, from which both tell how long a tick is.
    MTLTimestamp cpuStart = 0;
    MTLTimestamp gpuStart = 0;
    std::array<std::uint64_t, PassTimes::kMaxPasses * 2U> timestamps{};
};

} // namespace haylen::gpu::metal
