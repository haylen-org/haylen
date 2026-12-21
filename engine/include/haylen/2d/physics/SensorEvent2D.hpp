#pragma once

#include <cstdint>
#include <optional>

#include "haylen/2d/physics/Body2D.hpp"

namespace haylen::physics2d {

// A body that entered or left a sensor in the last step, with the index of the child of the compound of each body that met, which is nothing for a body of another shape.
struct SensorEvent2D {
    Body2D sensor;
    Body2D visitor;
    std::optional<std::uint32_t> sensorShape{};
    std::optional<std::uint32_t> visitorShape{};
};

} // namespace haylen::physics2d
