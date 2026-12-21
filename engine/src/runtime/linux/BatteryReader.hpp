#pragma once

#include <cstdint>

#include "haylen/platform/Battery.hpp"

namespace haylen::platform::linux {

// Reads the battery from the properties of the display device of UPower, which sums up the batteries of the system and leaves out those of devices such as mice. It compiles on every platform, so the tests of every host check it.
class BatteryReader final {
  public:
    // The properties of a power device of UPower: `IsPresent`, `Type`, `State` and `Percentage`.
    struct Device {
        bool present = false;
        std::uint32_t type = 0;
        std::uint32_t state = 0;
        double percentage = 0.0;
    };

    // The battery that the device describes, and `None` when the device is no battery or no battery is present.
    [[nodiscard]] static platform::Battery read(const Device& device);

  private:
    static constexpr std::uint32_t kBatteryType = 2;
    static constexpr std::uint32_t kCharging = 1;
    static constexpr std::uint32_t kDischarging = 2;
    static constexpr std::uint32_t kEmpty = 3;
    static constexpr std::uint32_t kFullyCharged = 4;
    static constexpr std::uint32_t kPendingCharge = 5;
    static constexpr std::uint32_t kPendingDischarge = 6;
};

} // namespace haylen::platform::linux
