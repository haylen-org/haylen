#pragma once

#include "haylen/3d/physics/Body.hpp"

namespace haylen::physics3d {

// A body that began or ended to overlap a sensor of a 3D world in a step.
struct SensorEvent3D {
    Body sensor;
    Body visitor;
};

} // namespace haylen::physics3d
