#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "3d/physics/TreeWorlds3D.hpp"
#include "3d/physics/VehicleComponent3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/BodyEvents3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::physics3d {

class PhysicsWorld3D;

// The `body3d` component type of 3D nodes: a rigid body that builds in the world of its tree at the place of its node. By default a dynamic body moves its node, a kinematic body follows its node and a static body stays where it was built, and the sync of a body turns either of the first two the other way. The pool places only the nodes of the bodies that the world reports awake, so a tree at rest costs nothing however many bodies it holds. It runs in the late phase, after the scenes stepped their worlds.
class BodyComponent3D final : public nodes::ComponentType {
  public:
    // The shape of the body, whose measures `size` gives.
    enum class Shape : std::uint8_t {
        Box,
        Sphere,
        Capsule,
        Cylinder,
    };

    // Which of a body and its node follows the other: the type of the body decides, so a dynamic body moves its node and a kinematic body follows its node, the node follows the body, such as a kinematic body that the app moves through its velocity, or the body follows the node, such as a dynamic body that a hand holds and that still pushes what it meets.
    enum class Sync : std::uint8_t {
        Type,
        Body,
        Node,
    };

    // A body as its properties set it. The size is the size of a box, the diameter of a sphere in `x`, and the diameter in `x` and the height in `y` of a capsule or a cylinder. A body without a mass takes the mass of its shape.
    struct Settings {
        Body3D::Type type = Body3D::Type::Dynamic;
        Shape shape = Shape::Box;
        math::Vec3 size{1.0F, 1.0F, 1.0F};
        std::optional<float> mass{};
        float friction = Body3D::kDefaultFriction;
        float restitution = 0.0F;
        float linearDamping = 0.05F;
        float angularDamping = 0.05F;
        float gravityScale = 1.0F;
        bool sensor = false;
        Body3D::Events events{};
        Sync sync = Sync::Type;

        static void describe(core::TypeBuilder<Settings>& type);

        friend bool operator==(const Settings&, const Settings&) = default;
    };

    // One body: its node, its settings, which are the values of its component, the world it built in and the body it built, whether it builds again in the next run, and the run that last placed its node.
    struct Entry {
        nodes3d::Node3D node{};
        Settings settings{};
        std::shared_ptr<PhysicsWorld3D> world{};
        std::optional<Body3D> body{};
        bool pending = true;
        std::uint64_t placedRun = 0;

        // The listeners of the events of the body, which only a component that something listens to has.
        std::shared_ptr<BodyEvents3D::Signals> signals{};

        // The place that a body that follows its node moves to in the next steps, which it has only while its node is on.
        std::optional<Body3D::Transform> goal{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const BodyComponent3D& bodyType, nodes3d::NodeTree3D& owner) noexcept;
        ~Pool() override;
        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return entries.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &entries[index].settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &entries[index].settings;
        }

        // Checks the numbers of the settings and builds the body again in the next run. Throws `std::invalid_argument` for a number that is not finite and for a static body whose sync is not `type`.
        void apply(std::size_t index) override;
        void run(nodes::Phase phase, const Batch& batch) override;

        [[nodiscard]] const Entry& at(std::size_t index) const noexcept {
            return entries[index];
        }

        // The node of the component that built the body, or no node.
        [[nodiscard]] nodes3d::Node3D findNode(const Body3D& body) const noexcept;

        [[nodiscard]] BodyEvents3D::Signals& getSignals(std::size_t index);

      private:
        // An event of a step for one of the two bodies, with the listeners that hear it.
        struct Notice {
            std::shared_ptr<BodyEvents3D::Signals> signals;
            BodyEvents3D::Event event;
        };

        // Follows the steps of the world that the tree holds now, or of none.
        void attach(const std::shared_ptr<PhysicsWorld3D>& world);

        // Tells the listeners what their bodies met in the last step. A listener may change the components, so every event is collected before the first one runs, and nothing of the pool is read after it.
        void report() const;
        void collect(BodyEvents3D::Kind kind, const ContactEvent3D& contact, std::vector<Notice>& notices) const;
        void collectSide(BodyEvents3D::Kind kind, const ContactEvent3D& contact, std::vector<Notice>& notices) const;

        // Lets go of every body when the tree changes its world, so each builds again in the new one.
        void releaseAll();
        void release(Entry& entry);

        // Follows the nodes that turned on or off since the run before: the body of a node that is off stops and leaves the simulation, and it returns at rest where its node stands.
        void followActive(const Batch& batch);
        static void rest(const Entry& entry);
        static void resume(const Entry& entry);
        void build(std::size_t index, const std::shared_ptr<PhysicsWorld3D>& world);
        void buildPending(const std::shared_ptr<PhysicsWorld3D>& world, const Batch& batch);
        // Reads where the nodes that bodies follow stand.
        void readGoals();
        // Moves the bodies that follow their nodes, which arrive with the last fixed step of the frame.
        void follow(float stepSeconds) const;
        void prepareStep(float stepSeconds);
        // Moves the places that bodies go to with the origin of the world.
        void shift(math::Vec3 offset);
        // Teleports the bodies whose nodes the app placed since the last step or run, besides those that follow their nodes, which move there.
        void followPlaced();
        // Places the nodes of the awake bodies that move their nodes, and once more the nodes placed in the run before whose bodies fell asleep since, at the place they rest. A node under a parent scaled to nothing takes its place once the parent grows again.
        void placeAwake(PhysicsWorld3D& world, const Batch& batch);
        [[nodiscard]] bool place(const Entry& entry, bool blend) const;
        void forget(std::size_t index);

        [[nodiscard]] static bool followsNode(const Settings& settings) noexcept;
        [[nodiscard]] static bool movesNode(const Settings& settings) noexcept;

        std::shared_ptr<const TreeWorlds3D> worlds;
        const core::FrameClock* clock = nullptr;
        nodes3d::NodeTree3D& tree;
        std::vector<Entry> entries;
        // Whether the node of each entry was on in the run before, by the index of the entry.
        std::vector<std::uint8_t> active;
        std::shared_ptr<PhysicsWorld3D> attached;
        core::Connection followHook;
        core::Connection reportHook;
        core::Connection originHook;
        std::size_t listenedCount = 0;
        std::unordered_map<std::uint64_t, std::size_t> byBody;

        // The place of each entry by the slot of its node, and the nodes that somebody placed, which every step and run reuses.
        std::unordered_map<std::uint32_t, std::size_t> bySlot;
        std::vector<nodes::NodeTree::Placed> written;
        std::vector<std::size_t> pending;
        std::vector<std::size_t> building;
        std::vector<std::uint64_t> following;
        std::vector<Body3D> awake;
        std::vector<std::uint64_t> placed;
        std::vector<std::uint64_t> placing;
        std::uint64_t runCount = 0;
    };

    // Registers the values of a body in the types of the engine. The vehicles are the type of the components whose chassis are bodies of nodes too.
    BodyComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeWorlds3D> attachments, std::shared_ptr<const VehicleComponent3D> vehicles);

    // The body that the component built, or nothing before its tree has a world or while it waits to build. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static std::optional<Body3D> findBody(const nodes::Component& component);

    // The node of the tree whose `body3d` or `vehicle3d` component built the body, or no node.
    [[nodiscard]] nodes3d::Node3D findNode(const nodes3d::NodeTree3D& tree, const Body3D& body) const noexcept;

    // The listeners of the events of the body. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static BodyEvents3D::Signals& getSignals(const nodes::Component& component);

    // The clock whose interpolation blends the bodies of a world that interpolates, which the plugin sets as it starts.
    void setClock(const core::FrameClock* value) noexcept {
        clock = value;
    }

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "body3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<BodyEvents3D::Kind>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

  private:
    // The fields of an event by their names, where the bodies are the handles of `haylen.physics3d.Worlds3D` and the node its key, 0 for none.
    [[nodiscard]] static core::Variant describe(const BodyEvents3D::Event& event);

    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::LateUpdate};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    std::shared_ptr<const TreeWorlds3D> worlds;
    std::shared_ptr<const VehicleComponent3D> vehicleType;
    const core::FrameClock* clock = nullptr;
};

} // namespace haylen::physics3d

namespace haylen::core {

template <> struct EnumNames<haylen::physics3d::BodyComponent3D::Sync> : EnumTable<haylen::physics3d::BodyComponent3D::Sync> {
    static constexpr std::array<Entry, 3> kNames{{{"type", Value::Type}, {"body", Value::Body}, {"node", Value::Node}}};
};

template <> struct EnumNames<haylen::physics3d::BodyComponent3D::Shape> : EnumTable<haylen::physics3d::BodyComponent3D::Shape> {
    static constexpr std::array<Entry, 4> kNames{{{"box", Value::Box}, {"sphere", Value::Sphere}, {"capsule", Value::Capsule}, {"cylinder", Value::Cylinder}}};
};

} // namespace haylen::core
