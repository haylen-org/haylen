#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"

namespace haylen::lua::animation3d {

// A pose that Lua holds, with the sampler of each clip it sampled and its cursors, so sampling the same clips frame after frame binds each one once, until nothing else holds the clip, and the weights of the last mask, which the next mask reuses.
struct ScriptedPose3D {
    // A clip that the pose samples, bound to its skeleton once, with the cursors of its tracks.
    struct Bound {
        std::shared_ptr<const haylen::animation3d::PoseSampler3D> sampler;
        std::vector<std::size_t> cursors;
    };

    haylen::animation3d::Pose3D pose;
    std::vector<Bound> bound;
    std::vector<float> mask;
};

} // namespace haylen::lua::animation3d
