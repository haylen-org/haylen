#pragma once

namespace haylen::nodes3d {

// How the origin of a tree of 3D nodes follows a node, in meters.
struct OriginFollow3D {
    // How far the node goes from the origin before the origin moves to it, at least one step.
    float distance = 1024.0F;

    // The origin moves by whole steps on each axis, so what repeats over the world, such as a texture whose tile divides the step, stays in place.
    float step = 64.0F;
};

} // namespace haylen::nodes3d
