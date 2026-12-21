#pragma once

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Shape.hpp"

namespace haylen::physics2d {

// A body that entered or left a sensor in the last step, with the shape of the sensor and the shape of the visitor.
struct SensorEvent2D {
    Body2D sensor;
    Body2D visitor;
    Shape sensorShape;
    Shape visitorShape;
};

} // namespace haylen::physics2d
