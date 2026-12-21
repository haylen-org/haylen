#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionFilter.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class ArticulationContacts3D;
class ArticulationDynamics3D;
class ArticulationSolver3D;
class World;

// An articulated body of a 3D world in reduced coordinates, such as a chain under a heavy load, a ragdoll that never comes apart, a crane or a robot arm: a tree of links whose state is the place of its root and the angles and offsets of its joints alone, so no joint can open, stretch or drift whatever the masses and loads, which the joints between separate bodies cannot promise. Each step solves the whole tree at once with its mass matrix, including its contacts with the bodies it touches, the limits of its joints and the springs that drive them, and then moves each link as a kinematic body of the world to where the tree puts it, so raycasts, contacts and nodes see the links as bodies and dynamic bodies are pushed by them. The links never collide with each other. It never sleeps, and it owns its links, which the app reads but never moves, retypes, reshapes or destroys, and takes them out of the world when it is destroyed. It must go before its world, and the state that `World::save` keeps and the hash of the world hold its state.
class Articulation3D final {
  public:
    static constexpr std::size_t kMaxLinks = 64;
    static constexpr int kMaxSubsteps = 16;
    static constexpr int kMaxIterations = 64;

    // How a link moves against its parent, or against the world for the root: `free` lets the root move and turn as it pleases, `fixed` welds it, `revolute` turns it around the axis, `prismatic` slides it along the axis and `spherical` turns it every way around the point, as a shoulder does. Only the root takes `free`.
    enum class JointType : std::uint8_t {
        Free,
        Fixed,
        Revolute,
        Prismatic,
        Spherical,
    };

    // A link of `shape` placed in the world at the start, with its mass in kilograms or the mass of its shape. Its joint to `parent`, the index of a link listed before it, or to the world for the root, which is the first link and the only one without a parent, holds at `point` in the world and turns or slides along `axis` in the world. A revolute joint turns from `lower` to `upper` radians and a prismatic joint slides from `lower` to `upper` meters, measured from where they start, and a spherical joint turns the axis of the link within the cone of `swingLimit` radians and twists around it from `lower` to `upper` radians. A limit that is not set does not hold. Each joint slows by its `damping`, in newton meter seconds per radian or newton seconds per meter, and its spring of `stiffness`, in newton meters per radian or newtons per meter, pulls it toward its target, which is where it starts until `setJointTarget` moves it. The friction is that of the contacts of the link.
    struct Link {
        std::optional<std::size_t> parent{};
        JointType joint = JointType::Spherical;
        std::shared_ptr<const CollisionShape3D> shape{};
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        std::optional<float> mass{};
        math::Vec3 point{};
        math::Vec3 axis{0.0F, 1.0F, 0.0F};
        std::optional<float> lower{};
        std::optional<float> upper{};
        std::optional<float> swingLimit{};
        float damping = 0.0F;
        float stiffness = 0.0F;
        float friction = 0.2F;
    };

    // Each step of the world splits into `substeps`, each of which solves the contacts and limits of the tree in `iterations`, since light links under a heavy load or a hard pull swing faster than a step of a frame can follow.
    struct Options {
        std::vector<Link> links{};
        int substeps = 4;
        int iterations = 8;
        CollisionFilter filter{};
    };

    // Throws `std::invalid_argument` with a sentence that names the option for no links, too many, a root that is not the first link, a parent that does not come before its link, a free joint below the root, a shape that has no volume, values that are not finite or out of their range, limits that a joint does not take and the values that `World::addBody` refuses, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed. An articulation that fails leaves none of its links in the world.
    Articulation3D(World& owner, Options settings);
    ~Articulation3D();

    Articulation3D(const Articulation3D&) = delete;
    Articulation3D& operator=(const Articulation3D&) = delete;

    // Takes the links out of the world at once. Destroying a destroyed articulation, or one whose world is gone, does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept;

    [[nodiscard]] std::size_t getLinkCount() const noexcept {
        return links.size();
    }

    // Throws `std::out_of_range` for a link past the last one and `std::logic_error` once the articulation is destroyed.
    [[nodiscard]] Body getLink(std::size_t index) const;
    [[nodiscard]] JointType getJointType(std::size_t index) const;

    // The angle in radians of a revolute joint, or the offset in meters of a prismatic one, from where it started, and how fast it changes. Setting them places the links at once. Throws `std::out_of_range` for a link past the last one, `std::logic_error` for a joint of another type or once the articulation is destroyed, and `std::invalid_argument` for a value that is not finite.
    [[nodiscard]] float getJointPosition(std::size_t index) const;
    void setJointPosition(std::size_t index, float value);
    [[nodiscard]] float getJointVelocity(std::size_t index) const;
    void setJointVelocity(std::size_t index, float value);

    // The rotation of a spherical joint from where it started, in the space of its link, and its angular velocity in radians per second in that space. Throws as `getJointPosition` does, for a joint that is not spherical.
    [[nodiscard]] math::Quat getJointRotation(std::size_t index) const;
    void setJointRotation(std::size_t index, const math::Quat& value);
    [[nodiscard]] math::Vec3 getJointAngularVelocity(std::size_t index) const;
    void setJointAngularVelocity(std::size_t index, math::Vec3 value);

    // Moves the target that the spring of a revolute or prismatic joint pulls toward, or that of a spherical joint, such as the pose of an animation that a ragdoll follows. Throws as the setters of the joint do.
    void setJointTarget(std::size_t index, float value);
    void setJointTarget(std::size_t index, const math::Quat& value);

    // Pushes a link in the next step with a force in newtons at a point of the world, or at its center of mass, or turns it with a torque in newton meters. Throws `std::out_of_range` for a link past the last one, `std::invalid_argument` for a value that is not finite and `std::logic_error` once the articulation is destroyed.
    void applyForce(std::size_t index, math::Vec3 force, std::optional<math::Vec3> point = std::nullopt);
    void applyTorque(std::size_t index, math::Vec3 torque);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    friend class World;

    void check() const;
    void checkLink(std::size_t index, const Link& link) const;
    void requireLive() const;
    void requireLink(std::size_t index) const;
    void requireSingle(std::size_t index) const;
    void requireSpherical(std::size_t index) const;
    void build();

    // Solves the tree for one step of the world and moves its links to where it ends.
    void step(float deltaSeconds);

    // Places the links at once where the state puts them, after the app changed it.
    void placeLinks();

    // The state of the tree, its coordinates and then its velocities, which `World::save` keeps and the hash of the world mixes.
    [[nodiscard]] std::size_t getStateSize() const noexcept;
    void writeState(std::vector<float>& values) const;
    void readState(std::span<const float> values);
    void mixState(core::Fnv1a<std::uint64_t>& hash) const noexcept;

    World& world;
    Options options;
    std::vector<Body> links;
    std::unique_ptr<ArticulationDynamics3D> dynamics;
    std::unique_ptr<ArticulationSolver3D> solver;
    std::unique_ptr<ArticulationContacts3D> contacts;
    std::vector<double> forces;
    std::vector<double> velocities;
    std::uint64_t hook = 0;
    std::uint64_t ending = 0;
    std::uint64_t origin = 0;
    bool destroyed = false;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Articulation3D::JointType> : EnumTable<haylen::physics3d::Articulation3D::JointType> {
    static constexpr std::array<Entry, 5> kNames{{{"free", Value::Free}, {"fixed", Value::Fixed}, {"revolute", Value::Revolute}, {"prismatic", Value::Prismatic}, {"spherical", Value::Spherical}}};
};

} // namespace haylen::core
