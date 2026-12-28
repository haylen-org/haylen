#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/animation/Pose3D.hpp"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/WorldHelper3D.hpp"
#include "haylen/3d/physics/WorldState3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::animation3d {

class SkeletonModifier3D;

} // namespace haylen::animation3d

namespace haylen::physics3d {

class RagdollModifier3D;
class PhysicsWorld3D;

// A ragdoll of a 3D world built from a skeleton: a dynamic body for each bone that has a part, joined to the body of its nearest ancestor with a part by a swing twist joint at the bone, whose cone and twist limits keep the limb within its natural reach. The bodies of a joint never collide with each other, while the other parts of a ragdoll do, so an arm rests on the chest. A ragdoll goes limp, follows an animated pose with the motors of its joints by a strength from 0 to 1, or moves as kinematic bodies along an animated pose, which it leaves with the velocities it had for a smooth fall, and it reads its pose back into the pose of the skeleton, so an animation blends from it, such as getting up. Its skeleton modifier joins it to an animator, which then drives the ragdoll by its animation and shows where its bodies are. It owns its bodies and joints and takes them out of the world when it is destroyed.
class Ragdoll3D final : public std::enable_shared_from_this<Ragdoll3D>, public WorldHelper3D {
  public:
    // A part of the ragdoll on the bone named `bone`: its shape placed in the space of the bone, its mass in kilograms or the mass of its shape, and the limits of its joint to its parent part. The twist axis in the space of the bone points along the limb, the swing limit is the half angle of the cone that the limb turns in, and the twist limits turn it around its own axis, all in radians.
    struct Part {
        std::string bone{};
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        std::optional<float> mass{};
        math::Vec3 axis{0.0F, 1.0F, 0.0F};
        float swingLimit = 0.5F;
        float twistLower = -0.3F;
        float twistUpper = 0.3F;
    };

    // The ragdoll starts in the rest pose of the skeleton at the placement in the world, with every part dynamic and its motors off. The motors of its joints drive toward a pose through a spring of `motorFrequency` hertz and the damping ratio, with at most `maxMotorTorque` newton meters at a strength of 1. Exactly one part has no ancestor with a part, its root, which only the motors of its children and gravity move.
    struct Options {
        std::shared_ptr<const animation3d::Skeleton3D> skeleton{};
        std::vector<Part> parts{};
        Body3D::Transform placement{};
        float motorFrequency = 8.0F;
        float motorDamping = 1.0F;
        float maxMotorTorque = 500.0F;
        float linearDamping = 0.05F;
        float angularDamping = 0.2F;
        CollisionFilter3D filter{};
    };

    // Throws `std::invalid_argument` with a sentence that names the option for a missing skeleton, no parts, a bone that the skeleton lacks or that two parts name, more than one root part, motor values out of range and the values that `PhysicsWorld3D::addBody` and `PhysicsWorld3D::addJoint` refuse, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed.
    Ragdoll3D(PhysicsWorld3D& owner, Options settings);
    ~Ragdoll3D() override;

    Ragdoll3D(const Ragdoll3D&) = delete;
    Ragdoll3D& operator=(const Ragdoll3D&) = delete;

    static void describe(core::TypeBuilder<Ragdoll3D>& type);

    // Takes the bodies and joints of the ragdoll out of the world at once. Destroying a destroyed ragdoll, or one whose world is gone, does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    // The lifetime of the ragdoll, which ends as it is destroyed, for what follows it without owning it.
    [[nodiscard]] core::Lifetime getLifetime() const noexcept {
        return lifetime.getLifetime();
    }

    // The world of the ragdoll, which an ended ragdoll may have outlived.
    [[nodiscard]] PhysicsWorld3D& getWorld() const noexcept {
        return world;
    }

    [[nodiscard]] std::size_t getPartCount() const noexcept {
        return parts.size();
    }

    // The root part, the one without an ancestor that has a part.
    [[nodiscard]] std::size_t getRootPart() const noexcept {
        return root;
    }

    // The part on the bone, or nothing for a bone without a part.
    [[nodiscard]] std::optional<std::size_t> findPart(std::string_view bone) const;

    // The body of a part, and the joint to its parent part, which the root part lacks. Throws `std::out_of_range` for a part past the last one.
    [[nodiscard]] Body3D getBody(std::size_t part) const;
    [[nodiscard]] std::optional<Joint3D> getJoint(std::size_t part) const;

    // Places every part where the pose and the placement put its bone, at rest, such as when the ragdoll starts from the pose of an animation. Throws `std::invalid_argument` for a pose of another skeleton, and `std::logic_error` once the ragdoll is destroyed.
    void setPose(const animation3d::Pose3D& pose, const Body3D::Transform& placement);

    // Moves every part as a kinematic body to where the pose and the placement put its bone by the end of the seconds, so an animated character pushes what it touches. A ragdoll that turns dynamic afterward keeps the velocities of these moves, so it falls on from the motion of the animation. Throws as `setPose` does, and `std::logic_error` for a ragdoll that is not kinematic.
    void moveToPose(const animation3d::Pose3D& pose, const Body3D::Transform& placement, float seconds);

    // Gives every joint the rotation of the pose as the target of its motors, which drive toward it by the strength. Throws as `setPose` does.
    void driveToPose(const animation3d::Pose3D& pose);

    // A kinematic ragdoll follows `moveToPose`, and a dynamic one falls and follows its motors.
    [[nodiscard]] bool isKinematic() const;
    void setKinematic(bool value);

    // How hard the motors follow the target pose, from 0, which leaves the ragdoll limp, to 1, which drives at `maxMotorTorque`, so raising it over time blends a limp ragdoll into an animated stance. Throws `std::invalid_argument` for a strength outside 0 to 1.
    [[nodiscard]] float getMotorStrength() const noexcept {
        return motorStrength;
    }
    void setMotorStrength(float value);

    // Writes the local transforms of the bones with parts into the pose, from where the bodies are, and returns the placement that keeps the local transform of the root bone of the pose, so an animation blends from the fallen ragdoll to a clip that gets up. The bones without parts keep their local transforms. Allocates nothing. Throws as `setPose` does.
    [[nodiscard]] Body3D::Transform readPose(animation3d::Pose3D& pose) const;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // The skeleton modifier that joins the ragdoll to one animator of its skeleton: a kinematic ragdoll follows the pose before the modifier, which it leaves as it is, so the animated character pushes what it touches, and a dynamic ragdoll takes that pose as the target of its motors while the modifier writes the bones with parts as the bodies stand, mixed with the animation by the weight of the modifier. Fading that weight blends the animation into the fallen ragdoll and the fallen ragdoll back into a clip that gets up. The first update after it joins, or after `reset`, places the parts at the pose at rest, and once the ragdoll is destroyed the modifier leaves the pose as it is. The node of the animator has no scale.
    [[nodiscard]] std::shared_ptr<animation3d::SkeletonModifier3D> getModifier() const;

    // The state of the helper, as `WorldHelper3D` describes.
    void saveState(WorldState3D::Writer& state) const override;
    [[nodiscard]] bool restoreState(WorldState3D::Reader& state) override;
    void hashLayout(core::Fnv1a<std::uint64_t>& hash) const override;
    void hashState(core::Fnv1a<std::uint64_t>& hash) const override;

  private:
    friend class RagdollModifier3D;

    // The name of the helper in the layout of a world.
    static constexpr std::string_view kStateKind = "ragdoll3d";

    // A part as the ragdoll built it: its bone, its parent part, its body and joint, and the frame of its joint in the space of its own body and of the body of its parent.
    struct Built {
        std::size_t bone = 0;
        std::optional<std::size_t> parent{};
        Body3D body;
        std::optional<Joint3D> joint{};
        math::Transform3D offset{};
        math::Quat frameInChild = math::Quat::identity();
        math::Quat frameInParent = math::Quat::identity();
    };

    void check() const;
    void requireLive() const;
    void requirePose(const animation3d::Pose3D& pose) const;
    [[nodiscard]] static Body3D::Transform toBody(const math::Transform3D& value);

    // The transform in the world of the bone of a part, for the scale that the pose gives the bone, from where its body stands.
    [[nodiscard]] static math::Transform3D toBone(const Built& built, math::Vec3 scale);
    [[nodiscard]] static math::Transform3D toTransform(const Body3D::Transform& value) noexcept;

    // Fills `worlds` with the transform of every bone in the world for the local transforms and the transform of the skeleton in the world.
    void computeWorlds(std::span<const math::Transform3D> local, const math::Transform3D& origin) const;

    // What the modifier does with the local transforms of a pose of the skeleton, as `setPose`, `moveToPose`, `driveToPose` and `readPose` do for the app: place the parts at rest, move them as kinematic bodies through the steps of the next seconds, give the motors their targets, and write the bones with parts as the bodies stand for the skeleton at the origin.
    void placeParts(std::span<const math::Transform3D> local, const math::Transform3D& origin);
    void moveParts(std::span<const math::Transform3D> local, const math::Transform3D& origin, float seconds);
    void driveParts(std::span<const math::Transform3D> local);
    void readParts(std::span<math::Transform3D> local, const math::Transform3D& origin) const;

    // Moves the parts toward the goals of `moveParts` in a step of the world, and moves the goals with the origin of the world.
    void followGoals(float deltaSeconds);
    void shift(math::Vec3 offset);

    void build();
    void applyMotors();

    PhysicsWorld3D& world;
    Options options;
    core::LifetimeSource lifetime;
    core::Connection ending;
    core::Connection hook;
    core::Connection originHook;
    std::vector<Built> parts;
    std::vector<std::optional<std::size_t>> partOfBone;
    std::size_t root = 0;
    std::shared_ptr<RagdollModifier3D> modifier;
    float motorStrength = 0.0F;
    bool kinematic = false;
    bool destroyed = false;

    // Where the modifier wants each part and the seconds left until then, or no goals while nothing moves the parts.
    std::vector<Body3D::Transform> goals;
    float goalSeconds = 0.0F;
    mutable std::vector<math::Transform3D> worlds;
};

} // namespace haylen::physics3d
