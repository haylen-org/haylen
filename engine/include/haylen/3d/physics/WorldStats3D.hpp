#pragma once

#include <cstddef>

namespace haylen::physics3d {

// The counts of a 3D physics world, its rigid bodies, its soft bodies and those of either that are awake, and what its last step cost: its time and the threads it ran on, with the temporary memory that the steps of the world work in and the most of it that any step needed, in bytes.
struct WorldStats3D {
    int bodies = 0;
    int softBodies = 0;
    int activeBodies = 0;
    int stepThreads = 0;
    float stepMilliseconds = 0.0F;
    std::size_t temporaryMemory = 0;
    std::size_t temporaryMemoryPeak = 0;
};

} // namespace haylen::physics3d
