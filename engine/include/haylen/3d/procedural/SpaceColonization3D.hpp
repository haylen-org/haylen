#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/TreeSkeleton3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::math {
class Random;
}

namespace haylen::procedural3d {

// Grows a tree into the room of its crown. Points of light fill the crown, every tip grows toward the points that are closest to it, and a point goes out once wood came near, so branches spread evenly, never cross and fill any shape. The same options and generator state always give the same tree, to the bit on every platform.
class SpaceColonization3D final {
  public:
    // The shape of the crown inside its box. A cone stands on the floor of the box with its tip at the top.
    enum class CrownShape : std::uint8_t {
        Ellipsoid,
        Cone,
        Box,
    };

    // The crown is a box in meters with a shape and as many points as `pointCount`, or the points of the caller, which leave the other three out. The wood starts at the root and grows in segments. A point draws the wood within the influence distance and goes out within the kill distance, which is at least one segment, so a shorter kill distance gives denser twigs. The lift draws every new segment toward the sky, or toward the ground when negative, against a pull of 1 of the points.
    struct Options {
        math::Box3D crown{{-1.5F, 1.5F, -1.5F}, {1.5F, 4.5F, 1.5F}};
        CrownShape shape = CrownShape::Ellipsoid;
        int pointCount = 600;
        std::span<const math::Vec3> points{};
        math::Vec3 root{};
        float segmentLength = 0.12F;
        float influenceDistance = 1.0F;
        float killDistance = 0.3F;
        float lift = 0.0F;
        TreeSkeleton3D::Thickness thickness{};
    };

    static constexpr std::size_t kMaxPoints = 1048576;

    // How many comparisons of points one tree makes at most, which bounds the time that it takes to a few seconds.
    static constexpr std::uint64_t kMaxComparisons = 268435456;

    // Throws `std::invalid_argument` for no points or more than `kMaxPoints`, a crown without room, a segment that is not above 0, a kill distance shorter than a segment, an influence distance shorter than the kill distance, a value that is not finite, wood of more nodes than a tree holds, or work of more than `kMaxComparisons` comparisons.
    [[nodiscard]] static TreeSkeleton3D grow(const Options& options, math::Random& random);

  private:
    class Growth;

    static void check(const Options& options);
    [[nodiscard]] static std::vector<math::Vec3> fillCrown(const Options& options, math::Random& random);
};

} // namespace haylen::procedural3d

namespace haylen::core {

template <> struct EnumNames<haylen::procedural3d::SpaceColonization3D::CrownShape> : EnumTable<haylen::procedural3d::SpaceColonization3D::CrownShape> {
    static constexpr std::array<Entry, 3> kNames{{{"ellipsoid", Value::Ellipsoid}, {"cone", Value::Cone}, {"box", Value::Box}}};
};

} // namespace haylen::core
