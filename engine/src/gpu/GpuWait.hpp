#pragma once

#include <chrono>
#include <format>
#include <string>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The one wait of every device for work of its GPU, which ends after `Device::kSilenceLimit`.
class GpuWait final {
  public:
    // The limit counts in slices of this length, so the time in which a debugger, the system or a machine that sleeps stops the process counts as one slice at most.
    static constexpr std::chrono::milliseconds kSlice{100};

    // Calls `waitSlice` with the length of a slice until it returns `true`, once the work finished or failed, and gives whether it did within the limit.
    template <typename WaitSlice> [[nodiscard]] static bool until(WaitSlice&& waitSlice) {
        for (std::chrono::milliseconds waited{0}; waited < Device::kSilenceLimit; waited += kSlice) {
            if (waitSlice(kSlice)) {
                return true;
            }
        }

        return false;
    }

    // The sentence of the log for a wait that reached the limit.
    [[nodiscard]] static std::string describeSilence() {
        return std::format("The GPU finished none of its work for {} seconds, so the app goes on with a new device.", Device::kSilenceLimit.count());
    }
};

} // namespace haylen::gpu
