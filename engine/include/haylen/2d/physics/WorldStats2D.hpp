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
    float stepMilliseconds = 0.0F;
    float collideMilliseconds = 0.0F;
    float solveMilliseconds = 0.0F;
    float continuousMilliseconds = 0.0F;
    float sleepMilliseconds = 0.0F;
    float hookMilliseconds = 0.0F;
};

} // namespace haylen::physics2d
