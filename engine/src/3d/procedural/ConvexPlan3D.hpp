#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "haylen/math/Vec2.hpp"

namespace haylen::procedural3d {

// A convex outline on the ground, wound with a positive `Geometry2D::signedArea`, whose every side carries a number that stays with it as lines cut the outline into pieces, such as the street that runs along it.
struct ConvexPlan3D {
    // A corner and the number of the side from it to the next one.
    struct Corner {
        math::Vec2 point{};
        int side = 0;
    };

    // The line through a point at a right angle to its normal, which has a length of one.
    struct Line {
        math::Vec2 point{};
        math::Vec2 normal{};

        [[nodiscard]] float getDistance(math::Vec2 position) const noexcept {
            return math::Vec2::dot(position - point, normal);
        }

        [[nodiscard]] Line getReversed() const noexcept {
            return {point, -normal};
        }
    };

    // The smallest rectangle around the outline that shares the direction of one of its sides.
    struct Frame {
        math::Vec2 center{};
        math::Vec2 along{};
        float length = 0.0F;
        float width = 0.0F;
    };

    // How near to a line in meters a corner counts as on it.
    static constexpr float kTolerance = 0.001F;

    std::vector<Corner> corners{};

    // Takes the corners of an outline in either winding, without those that repeat.
    [[nodiscard]] static ConvexPlan3D fromOutline(std::span<const math::Vec2> outline, int side);

    [[nodiscard]] bool isEmpty() const noexcept {
        return corners.size() < 3;
    }

    [[nodiscard]] bool isConvex() const;

    [[nodiscard]] math::Vec2 getEnd(std::size_t corner) const noexcept {
        return corners[(corner + 1) % corners.size()].point;
    }

    // The line along a side, whose normal points out of the outline.
    [[nodiscard]] Line getLine(std::size_t corner) const;

    [[nodiscard]] float getArea() const noexcept;
    [[nodiscard]] Frame getFrame() const;
    [[nodiscard]] std::vector<math::Vec2> getOutline() const;

    // What lies behind the line, where the distance is negative, whose new side takes the number. The two parts of a cut, one behind the line and one behind the reversed line, share their corners to the bit.
    [[nodiscard]] ConvexPlan3D cut(const Line& line, int side) const;

    // Moves every side in by the distance, which may leave nothing.
    [[nodiscard]] ConvexPlan3D inset(float distance) const;

    // Moves every side out by the distance. A corner that would run farther than twice the distance ends in a short side, which takes the number of the side after it.
    [[nodiscard]] ConvexPlan3D outset(float distance) const;
};

} // namespace haylen::procedural3d
