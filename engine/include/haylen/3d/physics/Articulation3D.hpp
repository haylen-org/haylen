#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionFilter3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class ArticulationContacts3D;
class ArticulationDynamics3D;
class ArticulationIslands3D;
class ArticulationSolver3D;
class PhysicsWorld3D;

// An articulated body of a 3D world in reduced coordinates, such as a chain under a heavy load, a ragdoll that never comes apart, a crane or a robot arm: a tree of links whose state is the place of its root and the angles and offsets of its joints alone, so no joint can open, stretch or drift whatever the masses and loads, which the joints between separate bodies cannot promise. Each step solves the whole tree at once with its mass matrix, including its contacts with the bodies it touches, the limits of its joints and the springs that drive them, and then moves each link as a kinematic body of the world to where the tree puts it, so raycasts, contacts and nodes see the links as bodies and dynamic bodies are pushed by them. The links never collide with each other. It falls asleep as bodies do and wakes when something touches it, and its root holds to the world or to a body that carries it: a dynamic body that the tree and the world move together, or a kinematic or static body that moves the base of the tree as it moves. It owns its links, which the app reads but never moves, retypes, reshapes or destroys, and takes them out of the world when it is destroyed. It must go before its world, and the state that `PhysicsWorld3D::save` keeps and the hash of the world hold its state.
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
        float friction = Body3D::kDefaultFriction;
    };

    // Each step of the world splits into `substeps`, each of which solves the contacts and limits of the tree in `iterations`, since light links under a heavy load or a hard pull swing faster than a step of a frame can follow. The root holds to the world, or with `parent` to a body of the same world, which the joint of the root links it to where both stand at the start. A dynamic parent and the tree are solved as one: its contacts and the joints that hold it join those of the links in the solve of the tree, with their springs and motors, as `Simulation3D::readJointRows` lists them, and the world leaves those joints out of its own step, the dynamic bodies that the contacts and joints reach join the solve with their gravity and the static and kinematic bodies that hold them up, and the pushes, forces, flotation and changes of velocity that the world and the app give it reach the whole tree, so a crane sinks the boat that carries it deeper and a cart tips under the arm that it carries. A kinematic parent carries the base of the tree with its own motion and an infinite mass, as a platform that moves carries an arm, and a static parent holds the base where it stands. The links and the parent never collide, and while the parent is gone or not enabled the tree sleeps where it stands. With `sleepEnabled` and the sleep of the world on, the tree falls asleep once every point of every link moves slower than the `sleepVelocity` of the world for its `timeBeforeSleep`, with a dynamic parent, together with the articulations close enough to touch it, and wakes when an awake body that its filter meets reaches the bounds of its links, when a body that it rests on leaves or changes, when its parent wakes or the app places it elsewhere, or when the app moves it, pushes it or moves the target of a joint.
    struct Options {
        std::vector<Link> links{};
        int substeps = 4;
        int iterations = 8;
        CollisionFilter3D filter{};
        std::optional<Body3D> parent{};
        bool sleepEnabled = true;
    };

    // Throws `std::invalid_argument` with a sentence that names the option for no links, too many, a root that is not the first link, a parent that does not come before its link, a free joint below the root, a free root that hangs from a parent, a parent that is not a live body of the world, a shape that has no volume, values that are not finite or out of their range, limits that a joint does not take and the values that `PhysicsWorld3D::addBody` refuses, `std::length_error` when the world holds `maxBodies` bodies already, and `std::logic_error` once the world is destroyed. An articulation that fails leaves none of its links in the world.
    Articulation3D(PhysicsWorld3D& owner, Options settings);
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
    [[nodiscard]] Body3D getLink(std::size_t index) const;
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

    // Moves the target that the spring of a revolute or prismatic joint pulls toward, or that of a spherical joint, such as the pose of an animation that a ragdoll follows, and wakes the tree. Throws as the setters of the joint do.
    void setJointTarget(std::size_t index, float value);
    void setJointTarget(std::size_t index, const math::Quat& value);

    // Pushes a link in the next step with a force in newtons at a point of the world, or at its center of mass, or turns it with a torque in newton meters. A force or torque that does not wake the tree acts only while it is awake and leaves its sleep timer running, as on a body. Throws `std::out_of_range` for a link past the last one, `std::invalid_argument` for a value that is not finite and `std::logic_error` once the articulation is destroyed.
    void applyForce(std::size_t index, math::Vec3 force, std::optional<math::Vec3> point = std::nullopt, bool wakes = true);
    void applyTorque(std::size_t index, math::Vec3 torque, bool wakes = true);

    // Where the root stands, its angular velocity and the velocity of its center of mass, as those of a body. Only a free root takes them, which the setters place at once and wake, so they throw `std::logic_error` for a root of another joint or once the articulation is destroyed, and `std::invalid_argument` for values that are not finite or a rotation without length.
    [[nodiscard]] Body3D::Transform getRootTransform() const;
    void setRootTransform(const Body3D::Transform& value);
    [[nodiscard]] math::Vec3 getRootLinearVelocity() const;
    void setRootLinearVelocity(math::Vec3 value);
    [[nodiscard]] math::Vec3 getRootAngularVelocity() const;
    void setRootAngularVelocity(math::Vec3 value);

    // Whether the tree is awake. Setting it puts the tree to sleep at once, with its joints at rest, or wakes it. Throws `std::logic_error` once the articulation is destroyed.
    [[nodiscard]] bool isAwake() const;
    void setAwake(bool value);

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

  private:
    friend class ArticulationIslands3D;
    friend class PhysicsWorld3D;

    // The time the tree has been still, whether it is awake and whether it still has to stop its links.
    static constexpr std::size_t kSleepStateSize = 2;

    // The velocities of the base that a parent carries, its angular velocity and the velocity of its origin, and the velocities of a dynamic parent that the tree gives it, which it keeps after the step of the world adds its gravity unless something else acts on it.
    static constexpr std::size_t kBaseDegrees = 6;
    static constexpr std::size_t kParentStateSize = 6;

    // The meters and the change of the cosine of half the turn within which a parent still stands where a sleeping tree left it.
    static constexpr float kStillDistance = 1.0e-3F;
    static constexpr float kStillTurn = 1.0e-6F;

    void check() const;
    void checkLink(std::size_t index, const Link& link) const;
    void requireLive() const;
    void requireLink(std::size_t index) const;
    void requireSingle(std::size_t index) const;
    void requireSpherical(std::size_t index) const;
    void requireFreeRoot() const;
    void build();

    // The joint of the dynamics that moves a link, which follows the joint of the body that the root hangs from.
    [[nodiscard]] std::size_t jointOf(std::size_t index) const noexcept {
        return index + (options.parent ? 1 : 0);
    }

    void wake() noexcept;

    // Whether the parent still lives and takes part in the simulation to carry the tree, whether the app placed it elsewhere since the tree fell asleep, and whether it moves with the tree as a dynamic body.
    [[nodiscard]] bool hasParent() const;
    [[nodiscard]] bool isParentElsewhere() const;
    [[nodiscard]] bool isParentDynamic() const;

    // Moves the base to where a dynamic parent stands, with the mass of the parent and the velocity that the tree gave it, and pushes the tree by what the world and the app did to the parent since then, with the gravity that the parent feels beyond that of the world.
    void readDynamicParent(float deltaSeconds);

    // Moves the base to where a kinematic or static parent stands and holds its next velocities at those of the parent.
    void readCarrier();

    // Places the base where the parent stands at the end of the step when it moves its center of mass and turns from where it started at these velocities.
    void placeBase(float deltaSeconds, const Body3D::Transform& start, math::Vec3 parentCenter, math::Vec3 angular, math::Vec3 linear);

    // Gives a dynamic parent the velocities of the base, less the gravity that the step of the world adds.
    void moveParent(float deltaSeconds);

    // Whether an awake body that the filter meets reaches the bounds of the links, the world woke a link, or the parent woke or stands elsewhere.
    [[nodiscard]] bool isDisturbed();

    // Stops the tree without its links, which the step of the world still moves to where the tree left them.
    void stop();

    // Puts the bodies of the links to sleep, so one that is awake under a sleeping tree is one that the world woke since.
    void restLinks();

    // Puts a tree whose parent is gone or not enabled to sleep.
    void settle();

    // Wakes a tree that something disturbs and tells whether the tree moves in this step: a tree without its parent and a tree that nothing wakes stand still. Every tree of the world settles first, so a tree that lost its parent wakes no other one.
    [[nodiscard]] bool prepare();
    [[nodiscard]] math::Box3D getBounds() const;

    // Everything that the links and a dynamic parent may touch in this step.
    [[nodiscard]] math::Box3D getReach() const;

    // Whether the filters let the links and the parent of either tree meet those of the other.
    [[nodiscard]] bool canMeet(const Articulation3D& other) const;
    [[nodiscard]] bool sharesParent(const Articulation3D& other) const;

    // The parts of a step that `ArticulationIslands3D` runs for each tree of an island, in this order: the base reads its parent, the tree joins the contacts of the island and finds its own, each substep predicts the velocities of the tree, adds the limits that they reach and integrates the ones that the island solved, the base lands and gives a dynamic parent its velocities, and the links move to where the tree puts them.
    void start(float deltaSeconds);
    void join(ArticulationContacts3D& contacts) const;
    void collect(ArticulationContacts3D& contacts, ArticulationSolver3D& solver, std::size_t tree);
    void predict(ArticulationSolver3D& solver, std::span<double> velocities, float seconds);
    void addLimits(ArticulationSolver3D& solver, std::size_t tree, std::span<double> velocities, float seconds) const;
    void integrate(std::span<const double> solved, float seconds);
    void finish(float deltaSeconds);
    void moveLinks(float deltaSeconds);
    [[nodiscard]] std::size_t getDegrees() const noexcept;

    // Counts the time that every point of the tree moves slower than the sleep velocity of the world, and tells whether it lasted long enough to sleep.
    [[nodiscard]] bool countSleep(float deltaSeconds);

    // Puts the tree and its dynamic parent to sleep, once every tree of its island is still. Its links rest after the step of the world.
    void fallAsleep();

    // Places the links at once where the state puts them, after the app changed it.
    void placeLinks();

    // The state of the tree, its coordinates, its velocities, the targets of its joints, the velocities that it gave a dynamic parent and then its sleep, which `PhysicsWorld3D::save` keeps. The hash of the world mixes all of it but the targets, which the app sets.
    [[nodiscard]] std::size_t getStateSize() const noexcept;
    void writeState(std::vector<float>& values) const;
    void readState(std::span<const float> values);
    void mixState(core::Fnv1a<std::uint64_t>& hash) const noexcept;

    PhysicsWorld3D& world;
    Options options;
    std::vector<Body3D> links;
    std::unique_ptr<ArticulationDynamics3D> dynamics;
    std::vector<double> forces;
    std::vector<Body3D> ignored;
    std::vector<Body3D> nearby;
    std::array<double, kBaseDegrees> held{};
    Body3D::Transform startTransform{};
    math::Vec3 startCenter{};
    math::Vec3 givenLinear{};
    math::Vec3 givenAngular{};
    float sleepTime = 0.0F;
    bool awake = true;
    core::Connection ending;
    core::Connection origin;
    bool destroyed = false;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::Articulation3D::JointType> : EnumTable<haylen::physics3d::Articulation3D::JointType> {
    static constexpr std::array<Entry, 5> kNames{{{"free", Value::Free}, {"fixed", Value::Fixed}, {"revolute", Value::Revolute}, {"prismatic", Value::Prismatic}, {"spherical", Value::Spherical}}};
};

} // namespace haylen::core
