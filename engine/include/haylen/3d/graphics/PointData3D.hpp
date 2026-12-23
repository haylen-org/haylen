#pragma once

#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The points of a cloud, a chart or a field of stars on the CPU, which `Points3D` draws and several of them may share. Data without points draws nothing.
struct PointData3D {
    std::vector<math::Vec3> points{};

    // One color in sRGB for each point, which the color of the whole multiplies.
    std::vector<math::Color> colors{};

    // One size for each point, which takes the place of the size of the whole.
    std::vector<float> sizes{};

    // One turn for each point in radians, counter-clockwise as the viewer sees it, which joins the turn of the whole.
    std::vector<float> rotations{};

    // Throws `std::invalid_argument` for values that are not finite, colors, sizes or rotations of another count than the points and sizes below 0.
    void validate() const;

    friend bool operator==(const PointData3D&, const PointData3D&) = default;
};

} // namespace haylen::graphics3d
