#pragma once

#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// A point where two bodies of a 3D world touch: where it lies in the world, how far apart the bodies are there along the normal in meters, which is negative while they overlap and positive for a gap that the solver already watches, and the impulse along the normal that the solver applied there in the last collision step, in newton seconds.
struct ContactPoint3D {
    math::Vec3 point{};
    float separation = 0.0F;
    float normalImpulse = 0.0F;
};

} // namespace haylen::physics3d
