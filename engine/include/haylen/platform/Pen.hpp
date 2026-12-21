#pragma once

#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// What a pen reports besides its place: how hard it presses from 0 to 1, how far it leans from upright toward the right and toward the bottom of the screen, and how far its barrel turns clockwise from its rest, from -pi to pi, all in radians. A platform or a pen that does not report one of them leaves it at rest.
struct Pen {
    float pressure = 0.0F;
    math::Vec2 tilt{};
    float rotation = 0.0F;
};

} // namespace haylen::platform
