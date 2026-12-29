#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <string>
#include <string_view>

#include "haylen/gpu/Device.hpp"

namespace haylen::gpu {

// The one wait of every device for work of its GPU, which ends after `Device::kSilenceLimit`, or after `Device::kProcessorSilenceLimit` where the processor draws.
class GpuWait final {
  public:
    // The limit counts in slices of this length, so the time in which a debugger, the system or a machine that sleeps stops the process counts as one slice at most.
    static constexpr std::chrono::milliseconds kSlice{100};

    // A GPU that no processor stands in for, as every one of Metal is.
    GpuWait() noexcept = default;

    explicit GpuWait(std::string_view adapterName) noexcept : limit(drawsOnProcessor(adapterName) ? Device::kProcessorSilenceLimit : Device::kSilenceLimit) {}

    // Calls `waitSlice` with the length of a slice until it returns `true`, once the work finished or failed, and gives whether it did within the limit.
    template <typename WaitSlice> [[nodiscard]] bool until(WaitSlice&& waitSlice) const {
        for (std::chrono::milliseconds waited{0}; waited < limit; waited += kSlice) {
            if (waitSlice(kSlice)) {
                return true;
            }
        }

        return false;
    }

    // The sentence of the log for a wait that reached the limit.
    [[nodiscard]] std::string describeSilence() const {
        return std::format("The GPU finished none of its work for {} seconds, so the app goes on with a new device.", limit.count());
    }

  private:
    // The names of the drivers that draw on the processor, which every graphics API reports as the name of the adapter: those of Mesa, the one that browsers and the Android emulator bring and WARP of Windows.
    [[nodiscard]] static bool drawsOnProcessor(std::string_view adapterName) noexcept {
        constexpr std::array<std::string_view, 4> kDrivers{"llvmpipe", "softpipe", "SwiftShader", "Microsoft Basic Render Driver"};
        return std::ranges::any_of(kDrivers, [adapterName](std::string_view driver) { return adapterName.find(driver) != std::string_view::npos; });
    }

    std::chrono::seconds limit = Device::kSilenceLimit;
};

} // namespace haylen::gpu
