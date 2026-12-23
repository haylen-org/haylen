#pragma once

#include <cstdint>

#include "haylen/3d/procedural/WaveFunctionCollapse3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::terrain3d {

// How a tile stands in its cell, one of the 24 ways to turn a cube onto itself: the side of the cell that its top points at, and the quarter turns that it makes before that around its own `y`, counterclockwise seen from above, which are the turns of `procedural3d::TileGrid3D`.
struct TileOrientation3D {
    using Direction = procedural3d::WaveFunctionCollapse3D::Direction;

    static constexpr int kTurns = 4;
    static constexpr int kCount = 24;

    Direction up = Direction::Up;
    int turns = 0;

    // The orientation of a number from 0 to 23, the direction in the order of `Direction` times four and the turns, which files keep. Throws `std::invalid_argument` for another number.
    [[nodiscard]] static TileOrientation3D fromIndex(int index);
    [[nodiscard]] constexpr int getIndex() const noexcept {
        return static_cast<int>(up) * kTurns + turns;
    }

    // The orientation nearest to a rotation, such as that of a tile that a person turned by hand. Throws `std::invalid_argument` for a rotation that is not finite or has a length of 0.
    [[nodiscard]] static TileOrientation3D fromRotation(const math::Quat& rotation);

    // The same orientation with its turns from 0 to 3, where turns past a full turn or below zero wrap around.
    [[nodiscard]] constexpr TileOrientation3D wrapped() const noexcept {
        return {up, ((turns % kTurns) + kTurns) % kTurns};
    }

    // The rotation, as a matrix of zeros and ones, so models that touch share their edges to the bit, and as a quaternion.
    [[nodiscard]] math::Mat3 toMatrix() const noexcept;
    [[nodiscard]] math::Quat toRotation() const noexcept;

    [[nodiscard]] constexpr bool operator==(const TileOrientation3D&) const noexcept = default;
};

} // namespace haylen::terrain3d
