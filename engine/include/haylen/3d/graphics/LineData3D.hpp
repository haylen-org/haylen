#pragma once

#include <cstdint>
#include <vector>

#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The points of the lines of 3D on the CPU, which `Lines3D` draws and several of them may share: one line through all of the points, a line for each run of them that `starts` begins, or a line of its own for each pair of points with `segments`. A color and a width for each point blend along each segment. Data without points draws nothing.
struct LineData3D {
    std::vector<math::Vec3> points{};

    // One color in sRGB for each point, which the color of the lines multiplies.
    std::vector<math::Color> colors{};

    // One width for each point, which takes the place of the width of the lines.
    std::vector<float> widths{};

    // The places of the first points of the lines, counted from 0, for data that holds several, where none makes all the points one line.
    std::vector<std::uint32_t> starts{};

    // Whether the last point of each line joins its first.
    bool closed = false;
    bool segments = false;

    // Throws `std::invalid_argument` for points, colors or widths that are not finite, colors or widths of another count than the points, widths below 0, starts that do not begin at the first point and rise within the points, and pairs that are closed, start lines or leave a point over.
    void validate() const;

    friend bool operator==(const LineData3D&, const LineData3D&) = default;
};

} // namespace haylen::graphics3d
