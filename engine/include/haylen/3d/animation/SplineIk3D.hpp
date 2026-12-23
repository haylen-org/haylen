#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/3d/animation/BoneChain3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `spline`: lays a chain of any length along a smooth curve from its root to the target, for spines, tails and tentacles. The curve leaves the root along the first bone as the clips posed it and arrives at the target along the direction in which the chain ends in the rest pose, turned by the rotation of the target, and every joint sits on the curve a bone's length from the joint above it. A chain longer than the curve goes on past the target along the end of the curve, and a shorter one stops before it.
class SplineIk3D final : public SkeletonModifier3D {
  public:
    // The number of straight pieces that follow the curve.
    static constexpr std::size_t kSamples = 32;

    struct Settings {
        BoneChain3D chain{};
    };

    explicit SplineIk3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    // Reads the keys `root` and `tip` of a description.
    [[nodiscard]] static std::shared_ptr<SplineIk3D> read(const core::JsonReader& description);

  private:
    // Samples the cubic curve of four control points into its straight pieces.
    void sample(math::Vec3 start, math::Vec3 leave, math::Vec3 arrive, math::Vec3 end);

    // The first point of the curve, from the piece given on, that lies a length away from a joint, or else the point on the line that goes on past the end of the curve in the direction that it arrives in. The piece moves to the one that holds the point.
    [[nodiscard]] math::Vec3 place(math::Vec3 joint, float length, math::Vec3 arrive, std::size_t& piece) const;

    // How far along a line from its origin by its direction the line meets the sphere of a radius around a center that lies on or near it, ahead of the origin.
    [[nodiscard]] static float meet(math::Vec3 origin, math::Vec3 direction, math::Vec3 center, float radius);

    Settings settings;
    math::Vec3 restEnd{};
    std::vector<math::Vec3> points;
    std::array<math::Vec3, kSamples + 1> samples{};
};

} // namespace haylen::animation3d
