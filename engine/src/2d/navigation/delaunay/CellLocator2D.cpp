#include "2d/navigation/delaunay/CellLocator2D.hpp"

#include <algorithm>

#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d::delaunay {

bool CellLocator2D::isTight(const ClearCell2D& cell, math::Vec2 point) noexcept {
    return std::ranges::any_of(cell.getWalls(), [&](const math::Segment2D& wall) { return math::Geometry2D::distanceToSegment(wall, point) < cell.getDistance(); });
}

void CellLocator2D::visit(Cut& cut, std::uint32_t part, std::uint32_t region) {
    const std::pair<std::uint32_t, std::uint32_t> entry{part, region};
    if (region != ClearCell2D::kNoRegion && std::ranges::find(cut.reached, entry) == cut.reached.end()) {
        cut.reached.push_back(entry);
    }
}

std::uint32_t CellLocator2D::find(const ClearCell2D& cell, math::Vec2 point) {
    return find(cell, point, outer);
}

bool CellLocator2D::isTogether(const ClearCell2D& cell, math::Vec2 from, math::Vec2 to) {
    if (from == to || isTight(cell, from) || isTight(cell, to)) {
        return true;
    }

    // The way starts in every region that the cuts through the first point reach, and the second point lies in the part between the cuts on both of its sides.
    static_cast<void>(find(cell, from, outer));
    for (std::uint32_t part = 0; part < 3; ++part) {
        const std::array<math::Vec2, 3>& corners = outer.parts[part].getCorners();
        if (math::Vec2::cross(corners[0] - from, to - from) < 0.0F || math::Vec2::cross(corners[1] - from, to - from) > 0.0F) {
            continue;
        }

        const std::uint32_t region = find(outer.parts[part], to, inner);
        if (std::ranges::find(outer.reached, std::pair{part, region}) != outer.reached.end()) {
            return true;
        }
    }

    return false;
}

std::uint32_t CellLocator2D::find(const ClearCell2D& cell, math::Vec2 point, Cut& cut) {
    if (!cell.isBlocked()) {
        return 0;
    }
    if (isTight(cell, point)) {
        return cell.findClosestRegion(point);
    }

    // The point cuts the triangle into three parts that meet in it, each with a side of the triangle as its side 0, and the openings of the cuts lead from part to part.
    const std::array<math::Vec2, 3>& corners = cell.getCorners();
    cut.reached.clear();
    for (std::uint32_t part = 0; part < 3; ++part) {
        cut.parts[part].build({corners[part], corners[(part + 1) % 3], point}, cell.getWalls(), cell.getDistance());
        visit(cut, part, cut.parts[part].findRegionAt(2, 0.0F));
    }

    for (std::size_t index = 0; index < cut.reached.size(); ++index) {
        const auto [part, region] = cut.reached[index];
        for (const ClearCell2D::Opening& opening : cut.parts[part].getOpenings()) {
            if (opening.region != region) {
                continue;
            }

            // A side of the triangle has the same openings in the part and in the cell, and a cut runs the other way in the part across it.
            const float middle = (opening.low + opening.high) * 0.5F;
            if (opening.side == 0) {
                return cell.findRegionAt(static_cast<std::uint8_t>(part), middle);
            }

            const std::uint32_t next = opening.side == 1 ? (part + 1) % 3 : (part + 2) % 3;
            visit(cut, next, cut.parts[next].findRegionAt(opening.side == 1 ? 2 : 1, 1.0F - middle));
        }
    }

    return ClearCell2D::kNoRegion;
}

} // namespace haylen::navigation2d::delaunay
