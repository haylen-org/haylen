#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <vector>

#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

class ModifierPose3D;
class Skeleton3D;

// A chain of bones from a root bone down to a tip bone, each the parent of the next, such as a leg, a spine or a tail, which the solvers of inverse kinematics move.
class BoneChain3D final {
  public:
    // A solver passes over its chain at most this many times, so its work in a frame stays bounded whatever a script asks for.
    static constexpr std::size_t kMaxIterations = 1000;

    BoneChain3D() = default;
    BoneChain3D(std::string rootBone, std::string tipBone);

    [[nodiscard]] const std::string& getRoot() const noexcept {
        return root;
    }
    [[nodiscard]] const std::string& getTip() const noexcept {
        return tip;
    }

    // Finds the bones of the chain. Throws `std::invalid_argument` for a bone that the skeleton lacks and a tip that does not hang under the root.
    void bind(const Skeleton3D& skeleton);

    // The bones of the chain from the root to the tip, as of the last `bind`.
    [[nodiscard]] std::span<const std::size_t> getBones() const noexcept {
        return bones;
    }

    // Turns each bone of the chain from the root down so its next joint lies toward the point of the same place of the chain, which keeps the lengths of the bones. The points hold one place for each bone of the chain.
    void aim(ModifierPose3D& pose, std::span<const math::Vec3> points) const;

    // Turns the chain toward the goal and around the line to it, so its joints bend toward the pole, a direction in the space of the skeleton, before a solver passes over it. A chain that lies straight, which no solver bends for a goal on its line, bends into an arc toward the pole that brings its tip to the distance of the goal. A pole of zero or along the line, and a chain of one bone, change nothing.
    void bendTowardPole(ModifierPose3D& pose, math::Vec3 goal, math::Vec3 pole) const;

    // Turns the bone around the axis so what lies toward one direction comes to lie on the side of another, as a limb turns until its knee points forward, while what lies on the axis stays. A direction along the axis turns nothing.
    static void turnAround(ModifierPose3D& pose, std::size_t bone, math::Vec3 axis, math::Vec3 from, math::Vec3 toward);

    // Reads the names of the keys `root` and `tip` of a description.
    [[nodiscard]] static BoneChain3D read(const core::JsonReader& description);

    // Reads the key `pole` of a description, or zero without it.
    [[nodiscard]] static math::Vec3 readPole(const core::JsonReader& description);

    // Throws `std::invalid_argument` for a pole that is no finite direction.
    static void requirePole(math::Vec3 pole);

  private:
    // Turns every bone of the chain into an arc along the line that bulges to the side, whose tip lies at the distance from the root.
    void arch(ModifierPose3D& pose, math::Vec3 line, math::Vec3 side, float distance) const;

    // How far the tip of an arc lies from its root, whose first bone leaves the line by the angle and whose last one comes back by it.
    [[nodiscard]] float measureArc(ModifierPose3D& pose, float angle) const;

    // The angle of a bone of an arc over the line, from the angle of the first bone down to its opposite at the last one.
    [[nodiscard]] float getArcAngle(std::size_t index, float angle) const noexcept;

    std::string root;
    std::string tip;
    std::vector<std::size_t> bones;
};

} // namespace haylen::animation3d
