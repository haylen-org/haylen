#pragma once

#include <cstdint>

#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Pen.hpp"

namespace haylen::platform {

// A finger on the screen, or a pen that touches it, which reports what it does in `pen`.
struct TouchPoint {
    std::uint64_t id = 0;
    math::Vec2 position{};
    bool changed = false;
    bool fromPen = false;
    Pen pen{};
};

} // namespace haylen::platform
