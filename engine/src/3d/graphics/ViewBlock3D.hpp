#pragma once

#include <array>

namespace haylen::graphics3d {

// The view block of the surface program, laid out under the std140 rules: the matrix from the world to clip space, the row that gives the depth of a point along the camera, the two numbers that turn that depth into the depth of clip space for logarithmic depth, the matrix and the row of the frame before with the size of the view in pixels, which the motion of the G-buffer reads, and its pixels in a point of the screen, which contours and sprites read, the position of the camera, the time of the world, the right axis of the camera, the time of the world in the frame before and the up axis of the camera, each vector of three numbers sharing its 16 bytes with the time after it and the up axis with the side of the plane of a planar shadow that the camera stands on, which `getPlaneSide` gives and the block of two eyes leaves at 0, since the shaders that read it draw one eye at a time.
struct ViewBlock3D {
    std::array<float, 16> viewProjection{};
    std::array<float, 4> depthRow{};
    std::array<float, 4> clipDepth{};
    std::array<float, 16> previousViewProjection{};
    std::array<float, 4> previousDepthRow{};
    std::array<float, 4> pixels{};
    std::array<float, 3> eye{};
    float time = 0.0F;
    std::array<float, 3> right{};
    float previousTime = 0.0F;
    std::array<float, 4> up{};
};

} // namespace haylen::graphics3d
