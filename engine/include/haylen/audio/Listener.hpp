#pragma once

#include "haylen/math/Vec3.hpp"

namespace haylen::audio {

// The point of the world that hears positional voices, with the direction it faces, its up axis and the velocity that the Doppler effect reads, in the units of the world, meters in 3D. A 2D world places it at `z` 0 with the default directions, so its right is `+x`, as a 2D camera does.
struct Listener {
    math::Vec3 position{};
    math::Vec3 forward = math::Vec3::forward();
    math::Vec3 up = math::Vec3::up();
    math::Vec3 velocity{};
};

} // namespace haylen::audio
