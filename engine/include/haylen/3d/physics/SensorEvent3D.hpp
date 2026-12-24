#pragma once

#include "haylen/3d/physics/Body3D.hpp"

namespace haylen::physics3d {

// A body that began or ended to overlap a sensor of a 3D world in a step.
struct SensorEvent3D {
    Body3D sensor;
    Body3D visitor;
};

} // namespace haylen::physics3d
