#pragma once

#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "haylen/3d/animation/BoneChain3D.hpp"
#include "haylen/3d/animation/SkeletonModifier3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class JsonReader;
}

namespace haylen::animation3d {

// The kind `springBones`: lets chains of bones swing as springs in the world, such as hair, a tail, ears or the folds of clothes, so they lag behind as the character moves, sway back toward the pose of the clips, fall under gravity and stay out of spheres and capsules on the bones of the body. Each joint of a chain moves as a point that keeps the length of its bone, and the bones turn toward the points. It keeps the points and their velocities between updates, which the snapshots of the animator keep too, and it moves on while the points still swing.
class SpringBones3D final : public SkeletonModifier3D {
  public:
    // The longest step of the springs in seconds, so a long frame runs as several steps.
    static constexpr float kStep = 1.0F / 60.0F;

    // The most steps of one update, which share a longer frame among them.
    static constexpr std::size_t kMaxSteps = 16;

    // How far in meters a point moves in a step of `kStep` while it still swings.
    static constexpr float kRest = 1e-4F;

    // A sphere on a bone, or a capsule from its offset to its end, which the joints of the chains stay out of.
    struct Collider {
        std::string bone{};
        float radius = 0.05F;
        math::Vec3 offset{};
        std::optional<math::Vec3> end{};
    };

    struct Settings {
        std::vector<BoneChain3D> chains{};

        // How strongly each joint returns to where the clips put it, per second squared.
        float stiffness = 50.0F;

        // How fast the swing of each joint dies down, per second.
        float damping = 5.0F;

        // The acceleration that pulls every joint, in meters per second squared, none by default.
        math::Vec3 gravity{};

        // The radius in meters of each joint against the colliders.
        float radius = 0.02F;

        std::vector<Collider> colliders{};
    };

    // Throws `std::invalid_argument` for no chains, a stiffness, damping or radius that is not a finite number of at least zero, a gravity that is not finite and a collider whose radius is not a finite number above zero.
    explicit SpringBones3D(Settings value);

    [[nodiscard]] const Settings& getSettings() const noexcept {
        return settings;
    }

    // Throws `std::invalid_argument` for a chain or a collider that names a bone the skeleton lacks.
    void bind(const Skeleton3D& skeleton) override;
    void apply(ModifierPose3D& pose) override;

    [[nodiscard]] bool isMoving() const override {
        return swinging;
    }
    void reset() override;
    void save(std::vector<float>& values) const override;
    void restore(std::span<const float> values) override;
    void shiftOrigin(const math::DVec3& offset) override;

    // Reads the keys `chains`, a list of `{root, tip}`, `stiffness`, `damping`, `gravity`, `radius` and `colliders`, a list of `{bone, radius, offset, end}`, of a description.
    [[nodiscard]] static std::shared_ptr<SpringBones3D> read(const core::JsonReader& description);

  private:
    // A bone of a chain that turns toward the point of its child, with the place of the segment above it in the list or none for the first bone of a chain, and the place and the velocity of its child in the world.
    struct Segment {
        std::size_t bone = 0;
        std::size_t child = 0;
        std::optional<std::size_t> above{};
        math::Vec3 current{};
        math::Vec3 velocity{};
    };

    // What the clips give a segment in an update: where its bone sits, the direction toward its child and the length of the bone, in the world.
    struct Animated {
        math::Vec3 head{};
        math::Vec3 direction{};
        float length = 0.0F;
    };

    // A collider placed in the world for an update.
    struct Placed {
        math::Vec3 start{};
        math::Vec3 end{};
        float radius = 0.0F;
    };

    // Places the segments and the colliders in the world as the clips posed them.
    void measure(ModifierPose3D& pose);
    void step(float seconds);
    [[nodiscard]] math::Vec3 collide(math::Vec3 point, math::Vec3 head, float length) const;

    // The point moved along the line from the head so it lies the length away from it.
    [[nodiscard]] static math::Vec3 keepLength(math::Vec3 point, math::Vec3 head, float length);

    [[nodiscard]] static bool isSwinging(const Segment& segment) noexcept;
    [[nodiscard]] static bool isAmount(float amount);

    Settings settings;
    std::vector<Segment> segments;
    std::vector<Animated> animated;
    std::vector<std::size_t> colliderBones;
    std::vector<Placed> placed;
    bool started = false;
    bool swinging = false;
};

} // namespace haylen::animation3d
