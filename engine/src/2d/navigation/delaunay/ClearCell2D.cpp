#include "2d/navigation/delaunay/ClearCell2D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

#include "2d/navigation/delaunay/NavGraph2D.hpp"
#include "haylen/math/Geometry2D.hpp"

namespace haylen::navigation2d::delaunay {

math::Vec2 ClearCell2D::getPoint(std::uint8_t side, float share) const noexcept {
    return math::Vec2::lerp(corners[side], corners[(side + 1U) % 3U], share);
}

std::optional<std::pair<float, float>> ClearCell2D::findBlock(math::Vec2 start, math::Vec2 direction, const math::Segment2D& wall, float clearance) noexcept {
    if (direction.getLengthSquared() <= NavGraph2D::kEdgeTolerance * NavGraph2D::kEdgeTolerance) {
        return math::Geometry2D::distanceToSegment(wall, start) < clearance ? std::optional{std::pair{0.0F, 1.0F}} : std::nullopt;
    }

    // The points closer than the clearance to a wall form a capsule, which is convex, so the part of a line inside it is the span of its parts inside the two circles and the band between them.
    float low = std::numeric_limits<float>::infinity();
    float high = -std::numeric_limits<float>::infinity();
    const float squared = direction.getLengthSquared();
    for (const math::Vec2 center : {wall.start, wall.end}) {
        const math::Vec2 offset = start - center;
        const float half = math::Vec2::dot(direction, offset);
        const float discriminant = half * half - squared * (offset.getLengthSquared() - clearance * clearance);
        if (discriminant > 0.0F) {
            const float root = std::sqrt(discriminant);
            low = std::min(low, (-half - root) / squared);
            high = std::max(high, (-half + root) / squared);
        }
    }

    const math::Vec2 along = wall.end - wall.start;
    const float length = along.getLength();
    if (length > 0.0F) {
        const math::Vec2 axis = along / length;
        const math::Vec2 offset = start - wall.start;
        float bandLow = -std::numeric_limits<float>::infinity();
        float bandHigh = std::numeric_limits<float>::infinity();
        // clang-format off
        const auto clip = [&](float base, float slope, float minimum, float maximum) {
            if (std::fabs(slope) <= std::numeric_limits<float>::epsilon()) {
                if (base < minimum || base > maximum) {
                    bandLow = 1.0F;
                    bandHigh = 0.0F;
                }
                return;
            }

            const float first = (minimum - base) / slope;
            const float second = (maximum - base) / slope;
            bandLow = std::max(bandLow, std::min(first, second));
            bandHigh = std::min(bandHigh, std::max(first, second));
        };
        // clang-format on
        clip(math::Vec2::dot(offset, axis), math::Vec2::dot(direction, axis), 0.0F, length);
        clip(math::Vec2::cross(axis, offset), math::Vec2::cross(axis, direction), -clearance, clearance);
        if (bandLow < bandHigh) {
            low = std::min(low, bandLow);
            high = std::max(high, bandHigh);
        }
    }

    if (!(low < high) || high <= 0.0F || low >= 1.0F) {
        return std::nullopt;
    }

    return std::pair{std::max(low, 0.0F), std::min(high, 1.0F)};
}

ClearCell2D::Approach ClearCell2D::findApproach(const math::Segment2D& lhs, const math::Segment2D& rhs) noexcept {
    if (const std::optional<math::Vec2> crossing = math::Geometry2D::intersection(lhs, rhs)) {
        return {.distance = 0.0F, .middle = *crossing};
    }

    // Two segments that do not cross come closest at an end of one of them.
    Approach closest{.distance = std::numeric_limits<float>::infinity(), .middle = {}};
    // clang-format off
    const auto consider = [&closest](math::Vec2 end, const math::Segment2D& other) {
        const math::Vec2 foot = math::Geometry2D::closestPoint(other, end);
        const float gap = math::Vec2::distance(end, foot);
        if (gap < closest.distance) {
            closest = {.distance = gap, .middle = (end + foot) * 0.5F};
        }
    };
    // clang-format on
    consider(lhs.start, rhs);
    consider(lhs.end, rhs);
    consider(rhs.start, lhs);
    consider(rhs.end, lhs);
    return closest;
}

std::uint32_t ClearCell2D::findRoot(std::vector<std::uint32_t>& groups, std::uint32_t item) noexcept {
    while (groups[item] != item) {
        groups[item] = groups[groups[item]];
        item = groups[item];
    }

    return item;
}

void ClearCell2D::unite(std::vector<std::uint32_t>& groups, std::uint32_t lhs, std::uint32_t rhs) noexcept {
    const std::uint32_t left = findRoot(groups, lhs);
    const std::uint32_t right = findRoot(groups, rhs);
    groups[std::max(left, right)] = std::min(left, right);
}

bool ClearCell2D::isInside(math::Vec2 point) const noexcept {
    for (std::size_t side = 0; side < 3; ++side) {
        if (math::Vec2::cross(corners[(side + 1) % 3] - corners[side], point - corners[side]) < 0.0F) {
            return false;
        }
    }

    return true;
}

void ClearCell2D::build(const std::array<math::Vec2, 3>& triangle, std::span<const math::Segment2D> walls, float clearance) {
    corners = triangle;
    distance = clearance;
    near.clear();
    blocks.clear();
    for (const math::Segment2D& wall : walls) {
        const auto index = static_cast<std::uint32_t>(near.size());
        bool blocking = false;
        for (std::uint8_t side = 0; side < 3; ++side) {
            if (const std::optional<std::pair<float, float>> block = findBlock(corners[side], corners[(side + 1U) % 3U] - corners[side], wall, distance)) {
                blocks.push_back({.side = side, .low = block->first, .high = block->second, .wall = index});
                blocking = true;
            }
        }
        if (blocking) {
            near.push_back(wall);
        }
    }

    // A wall never runs through the inside of the triangle, so the area it blocks reaches the triangle only across a side, and a wall that blocks no side blocks nothing.
    std::ranges::sort(blocks, [](const Block& lhs, const Block& rhs) { return lhs.side != rhs.side ? lhs.side < rhs.side : lhs.low < rhs.low; });
    groups.resize(near.size());
    for (std::uint32_t index = 0; index < groups.size(); ++index) {
        groups[index] = index;
    }

    addOpenings();
    if (blocks.empty()) {
        regionCount = 1;
        return;
    }

    joinWalls();
    splitRegions();
}

void ClearCell2D::addOpenings() {
    openings.clear();
    std::size_t next = 0;
    for (std::uint8_t side = 0; side < 3; ++side) {
        const float length = math::Vec2::distance(corners[side], corners[(side + 1U) % 3U]);
        // clang-format off
        const auto addOpening = [&](float low, float high) {
            if ((high - low) * length > NavGraph2D::kEdgeTolerance || (low <= 0.0F && high >= 1.0F)) {
                openings.push_back({.side = side, .low = low, .high = high, .region = 0});
            }
        };
        // clang-format on

        // Two walls that block the same point of a side block it together.
        float reached = 0.0F;
        std::optional<std::uint32_t> reachedWall;
        for (; next < blocks.size() && blocks[next].side == side; ++next) {
            const Block& block = blocks[next];
            if (reachedWall && block.low <= reached) {
                unite(groups, *reachedWall, block.wall);
            } else {
                addOpening(reached, block.low);
            }
            if (!reachedWall || block.high > reached) {
                reached = block.high;
                reachedWall = block.wall;
            }
        }
        if (!reachedWall || reached < 1.0F) {
            addOpening(reached, 1.0F);
        }
    }
}

void ClearCell2D::joinWalls() {
    // Two walls closer than twice the distance leave no way between them, which matters where they come closest inside the triangle, since areas that meet across a side are together already.
    for (std::uint32_t index = 0; index < near.size(); ++index) {
        for (std::uint32_t other = index + 1; other < near.size(); ++other) {
            if (findRoot(groups, index) == findRoot(groups, other)) {
                continue;
            }

            const Approach approach = findApproach(near[index], near[other]);
            if (approach.distance < distance * 2.0F && isInside(approach.middle)) {
                unite(groups, index, other);
            }
        }
    }
}

bool ClearCell2D::isSeparated(const Opening& lhs, const Opening& rhs) {
    // Two places on the outline of a triangle are apart when one connected blocked area touches the outline on both ways from one to the other.
    const float first = static_cast<float>(lhs.side) + (lhs.low + lhs.high) * 0.5F;
    const float second = static_cast<float>(rhs.side) + (rhs.low + rhs.high) * 0.5F;
    touched.assign(near.size(), 0);
    for (const Block& block : blocks) {
        const float place = static_cast<float>(block.side) + (block.low + block.high) * 0.5F;
        std::uint8_t& arcs = touched[findRoot(groups, block.wall)];
        arcs |= place > std::min(first, second) && place < std::max(first, second) ? std::uint8_t{1} : std::uint8_t{2};
        if (arcs == 3U) {
            return true;
        }
    }

    return false;
}

void ClearCell2D::splitRegions() {
    regionCount = 0;
    for (std::size_t index = 0; index < openings.size(); ++index) {
        openings[index].region = kNoRegion;
        for (std::size_t other = 0; other < index && openings[index].region == kNoRegion; ++other) {
            if (!isSeparated(openings[other], openings[index])) {
                openings[index].region = openings[other].region;
            }
        }
        if (openings[index].region == kNoRegion) {
            openings[index].region = regionCount++;
        }
    }
}

std::uint32_t ClearCell2D::findClosestRegion(math::Vec2 point) const noexcept {
    std::uint32_t region = kNoRegion;
    float closest = std::numeric_limits<float>::infinity();
    for (const Opening& opening : openings) {
        const float gap = math::Geometry2D::distanceToSegment({getPoint(opening.side, opening.low), getPoint(opening.side, opening.high)}, point);
        if (gap < closest) {
            closest = gap;
            region = opening.region;
        }
    }

    return region;
}

std::uint32_t ClearCell2D::findRegionAt(std::uint8_t side, float share) const noexcept {
    for (const Opening& opening : openings) {
        if (opening.side == side && share >= opening.low && share <= opening.high) {
            return opening.region;
        }
    }

    return kNoRegion;
}

} // namespace haylen::navigation2d::delaunay
