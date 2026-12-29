#pragma once

namespace haylen::physics2d {

// The counts of a 2D physics world and the time each phase of its last step took, with the time its step hooks took.
struct WorldStats2D {
    int bodies = 0;
    int activeBodies = 0;
    int shapes = 0;
    int contacts = 0;
    int joints = 0;
    int islands = 0;
    float stepTime = 0.0F;
    float collideTime = 0.0F;
    float solveTime = 0.0F;
    float continuousTime = 0.0F;
    float sleepTime = 0.0F;
    float hookTime = 0.0F;
};

} // namespace haylen::physics2d
