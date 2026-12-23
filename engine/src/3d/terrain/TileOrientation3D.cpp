#include "haylen/3d/terrain/TileOrientation3D.hpp"

#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <stdexcept>

#include "haylen/math/Vec3.hpp"

namespace haylen::terrain3d {

TileOrientation3D TileOrientation3D::fromIndex(int index) {
    if (index < 0 || index >= kCount) {
        throw std::invalid_argument(std::format("The orientation of a tile is a number from 0 to {}, not {}.", kCount - 1, index));
    }

    return {static_cast<Direction>(index / kTurns), index % kTurns};
}

// The trace of the turn from one rotation to the other grows as the angle between them shrinks.
TileOrientation3D TileOrientation3D::fromRotation(const math::Quat& rotation) {
    const float length = rotation.getLengthSquared();
    if (!std::isfinite(length) || !(length > 0.0F)) {
        throw std::invalid_argument("The orientation of a tile needs a rotation that is finite and has a length above 0.");
    }

    const math::Mat3 wanted = rotation.getNormalized().toMatrix();
    TileOrientation3D nearest;
    float best = std::numeric_limits<float>::lowest();
    for (int index = 0; index < kCount; ++index) {
        const TileOrientation3D candidate = fromIndex(index);
        const math::Mat3 matrix = candidate.toMatrix();
        float likeness = 0.0F;
        for (std::size_t column = 0; column < 3; ++column) {
            likeness += math::Vec3::dot(wanted.getColumn(column), matrix.getColumn(column));
        }
        if (likeness > best) {
            best = likeness;
            nearest = candidate;
        }
    }

    return nearest;
}

// Each matrix tips the top of the tile onto its side by the shortest way, and a tile upside down turns over around `x`.
math::Mat3 TileOrientation3D::toMatrix() const noexcept {
    static constexpr math::Vec3 kX{1.0F, 0.0F, 0.0F};
    static constexpr math::Vec3 kY{0.0F, 1.0F, 0.0F};
    static constexpr math::Vec3 kZ{0.0F, 0.0F, 1.0F};
    static constexpr std::array<math::Mat3, 6> kTips{
        math::Mat3::fromColumns({0.0F, -1.0F, 0.0F}, kX, kZ), math::Mat3::identity(), math::Mat3::fromColumns(kX, kZ, {0.0F, -1.0F, 0.0F}), math::Mat3::fromColumns(kY, {-1.0F, 0.0F, 0.0F}, kZ), math::Mat3::fromColumns(kX, {0.0F, -1.0F, 0.0F}, {0.0F, 0.0F, -1.0F}), math::Mat3::fromColumns(kX, {0.0F, 0.0F, -1.0F}, kY),
    };
    static constexpr std::array<math::Mat3, 4> kQuarters{
        math::Mat3::identity(),
        math::Mat3::fromColumns({0.0F, 0.0F, -1.0F}, kY, kX),
        math::Mat3::fromColumns({-1.0F, 0.0F, 0.0F}, kY, {0.0F, 0.0F, -1.0F}),
        math::Mat3::fromColumns(kZ, kY, {-1.0F, 0.0F, 0.0F}),
    };
    return kTips[static_cast<std::size_t>(up)] * kQuarters[static_cast<std::size_t>(wrapped().turns)];
}

math::Quat TileOrientation3D::toRotation() const noexcept {
    return math::Quat::fromMatrix(toMatrix());
}

} // namespace haylen::terrain3d
