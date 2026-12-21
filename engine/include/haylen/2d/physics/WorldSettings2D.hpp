#pragma once

#include <optional>

#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// How a 2D world starts. Speeds are in world units per second. Unset speeds keep the values Box2D is tuned for in meters: a speed limit of 400 meters per second, overlaps pushed apart at up to 3 meters per second, and bounces and hit events from 1 meter per second. More than one thread steps the world on the job system the world receives, except on the web, which runs on one thread.
struct WorldSettings2D {
    math::Vec2 gravity{0.0F, 980.0F};
    float pixelsPerMeter = 64.0F;
    int subSteps = 4;
    int threads = 1;
    bool continuous = true;
    bool sleepEnabled = true;
    bool interpolate = false;
    float contactHertz = 30.0F;
    float contactDampingRatio = 10.0F;
    std::optional<float> contactPushSpeed{};
    std::optional<float> maxSpeed{};
    std::optional<float> restitutionThreshold{};
    std::optional<float> hitThreshold{};
};

} // namespace haylen::physics2d
