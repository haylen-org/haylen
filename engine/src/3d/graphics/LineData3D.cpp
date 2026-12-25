#include "haylen/3d/graphics/LineData3D.hpp"

#include <stdexcept>

#include "3d/graphics/PointListCheck3D.hpp"

namespace haylen::graphics3d {

void LineData3D::validate() const {
    PointListCheck3D::checkPoints("the lines of 3D", points);
    PointListCheck3D::checkColors("the lines of 3D", colors, points.size());
    PointListCheck3D::checkNumbers("the lines of 3D", "widths", widths, points.size(), true);
    if (segments) {
        if (closed || !starts.empty() || points.size() % 2 != 0) {
            throw std::invalid_argument("The lines of 3D with \"segments\" join their points in pairs, so they take an even count of points and neither \"closed\" nor \"starts\".");
        }

        return;
    }

    for (std::size_t line = 0; line < starts.size(); ++line) {
        const bool placed = line == 0 ? starts[line] == 0 : starts[line] > starts[line - 1];
        if (!placed || starts[line] >= points.size()) {
            throw std::invalid_argument("The \"starts\" of the lines of 3D must begin at the first point and rise from line to line within the points.");
        }
    }
}

} // namespace haylen::graphics3d
