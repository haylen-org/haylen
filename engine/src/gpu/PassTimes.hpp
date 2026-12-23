#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/PassTimeline.hpp"
#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The passes of each frame that a device measures while the engine asks for their times, and the times of the last frame that the GPU finished. A device gives each frame that it has in flight a slot, adds the passes of the frame to it in their order, and hands the times of the slot over once the GPU finished the frame, in the order of the frames.
class PassTimes final {
  public:
    // The passes of one frame that are measured, past which a frame leaves its passes out.
    static constexpr std::size_t kMaxPasses = 128;

    explicit PassTimes(std::size_t framesInFlight);

    // Measures the frames that begin from now on or none of them, and without measuring no times are left.
    void setEnabled(bool value) noexcept;

    // Opens the frame with the number in the slot, whose last frame the device collected or gives up.
    void beginFrame(std::size_t slot, std::uint64_t frame) noexcept;

    // Adds the next pass of the frame of the slot and returns its place among them, or nothing in a frame that is not measured or holds no more passes.
    [[nodiscard]] std::optional<std::size_t> addPass(std::size_t slot, std::string_view label, bool compute);

    [[nodiscard]] std::size_t getPassCount(std::size_t slot) const noexcept {
        return slots[slot].count;
    }

    // Takes what the GPU measured for the passes of the slot, the timestamps in nanoseconds at the start and the end of each pass, or the seconds of each pass, and keeps the times of the frame before when the timestamps cannot tell.
    void finishFrame(std::size_t slot, std::span<const std::uint64_t> timestamps);
    void finishFrame(std::size_t slot, std::span<const double> seconds);

    // The times of the last frame that finished, whose labels stay until the next one finishes.
    [[nodiscard]] std::span<const Device::PassTime> getTimes() const noexcept {
        return times;
    }

  private:
    struct Pass {
        std::string label;
        bool compute = false;
    };

    // The passes of a frame in storage that the later frames of the slot reuse, up to its count, and its number among the frames of the device.
    struct Slot {
        std::vector<Pass> passes;
        std::size_t count = 0;
        std::uint64_t frame = 0;
        bool measured = false;
    };

    void publish(Slot& slot, std::span<const double> seconds);

    std::vector<Slot> slots;
    std::vector<Pass> finished;
    std::vector<Device::PassTime> times;
    std::array<double, kMaxPasses> durations{};
    PassTimeline timeline;
    bool enabled = false;
};

} // namespace haylen::gpu
