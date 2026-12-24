#pragma once

#include <array>

namespace haylen::graphics3d {

// The view block of the surface program in a pass of two views, laid out under the std140 rules as `haylen/3d/draw3d.glsl` declares it with `HAYLEN_STEREO`: for each eye the matrix from the world to clip space and its matrix in the frame before, the rows of the depth along the eye now and in the frame before, and its position, right axis and up axis, then the numbers of logarithmic depth, the size of each eye in pixels, the times of the world, and the matrix from the world to the clip space of the group camera, whose clusters of lights both eyes read.
struct StereoViewBlock3D {
    std::array<std::array<float, 16>, 2> viewProjection{};
    std::array<std::array<float, 16>, 2> previousViewProjection{};
    std::array<std::array<float, 4>, 2> depthRow{};
    std::array<std::array<float, 4>, 2> previousDepthRow{};
    std::array<std::array<float, 4>, 2> eye{};
    std::array<std::array<float, 4>, 2> right{};
    std::array<std::array<float, 4>, 2> up{};
    std::array<float, 4> clipDepth{};
    std::array<float, 4> pixels{};
    std::array<float, 4> times{};
    std::array<float, 16> groupViewProjection{};
};

} // namespace haylen::graphics3d
