#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::physics3d {

// The gearbox of a 3D vehicle: an automatic one shifts up and down by the revolutions of the engine, and a manual one keeps the gear that the app sets. The ratios turn the engine into the wheels, first gear first, and the times in seconds are how long a shift takes, how long the clutch takes to bite and how long the gearbox waits before it shifts again. The strength of the clutch decides how fast it matches the engine to the wheels.
struct VehicleGearbox3D {
    enum class Mode : std::uint8_t {
        Automatic,
        Manual,
    };

    Mode mode = Mode::Automatic;
    std::vector<float> gearRatios{2.66F, 1.78F, 1.3F, 1.0F, 0.74F};
    std::vector<float> reverseGearRatios{-2.9F};
    float switchTime = 0.5F;
    float clutchReleaseTime = 0.3F;
    float switchLatency = 0.5F;
    float shiftUpRPM = 4000.0F;
    float shiftDownRPM = 2000.0F;
    float clutchStrength = 10.0F;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::VehicleGearbox3D::Mode> : EnumTable<haylen::physics3d::VehicleGearbox3D::Mode> {
    static constexpr std::array<Entry, 2> kNames{{{"automatic", Value::Automatic}, {"manual", Value::Manual}}};
};

} // namespace haylen::core
