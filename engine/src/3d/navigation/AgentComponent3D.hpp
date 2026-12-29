#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "3d/navigation/TreeMeshes3D.hpp"
#include "3d/navigation/WorldMeshes3D.hpp"
#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentEvents.hpp"
#include "haylen/nodes/ComponentPool.hpp"
#include "haylen/nodes/ComponentType.hpp"

namespace haylen::navigation3d {

// The `agent3d` component type of 3D nodes: an agent in the crowd of a navigation mesh of the world of its tree, which takes its node along. It runs once the crowds stepped, before the scenes update, so a script reads the nodes where they are in the frame and the bodies that follow them move in it.
class AgentComponent3D final : public nodes::ComponentType {
  public:
    // An agent as its properties set it: the name of the mesh it walks, its values in the crowd with the meanings of `Crowd3D::AgentOptions`, whether the agent moves and turns its node, or follows a node that the app moves, how fast the node turns toward its way in radians per second, 0 for a node that the app turns, and how close to its target it arrives, in meters.
    struct Settings {
        std::string mesh{};
        float radius = 0.6F;
        float height = 2.0F;
        float maxSpeed = 3.5F;
        float maxAcceleration = 8.0F;
        std::optional<float> collisionRange{};
        std::optional<float> pathOptimizationRange{};
        float separationWeight = 2.0F;
        Crowd3D::Avoidance avoidance = Crowd3D::Avoidance::High;
        bool anticipateTurns = true;
        bool optimizeVisibility = true;
        bool optimizeTopology = true;
        bool separation = false;
        Crowd3D::LinkTraversal linkTraversal = Crowd3D::LinkTraversal::Auto;
        float jumpHeight = 1.0F;
        float climbSpeed = 1.5F;
        bool movesNode = true;
        float turnSpeed = 8.0F;
        float stoppingDistance = 0.1F;

        static void describe(core::TypeBuilder<Settings>& type);

        // The values of the agent in a crowd, without its place and its filter.
        [[nodiscard]] Crowd3D::AgentOptions toOptions() const noexcept;
    };

    // One agent, which lives in a shared pointer, so one that its own listener removes ends its event first.
    struct Agent {
        nodes3d::Node3D node{};
        Settings settings{};
        NavQueryFilter3D filter{};

        // What the app asked of it, which it keeps while it is out of a crowd, with the target as a position of the tree.
        std::optional<math::Vec3> target{};
        std::optional<math::Vec3> steering{};

        // The mesh it joined with its id in the crowd there, and where it left its node, which another place of the node tells that the app moved it.
        std::shared_ptr<const WorldMeshes3D::Place> place{};
        Crowd3D::AgentId id = 0;
        math::Vec3 placed{};

        // Whether the node took the place of its agent the last time, which a node under a parent scaled to nothing cannot.
        bool nodePlaced = true;

        // Its place in the tree, which its crowd holds as a point of the mesh.
        [[nodiscard]] math::Vec3 getPosition() const {
            return place->toTree(node.getTree(), place->crowd->getPosition(id));
        }

        // Whether its values changed since the crowd took them, and how long it stands short of a target that no way reaches or comes no closer to one.
        bool changed = false;
        float standing = 0.0F;

        // The closest that its walk took it to its target, and the target of the walk it ended last while it still stands there, both on the mesh.
        float nearest = std::numeric_limits<float>::max();
        std::optional<math::Vec3> reached{};

        void beginWalk() noexcept {
            standing = 0.0F;
            nearest = std::numeric_limits<float>::max();
            reached.reset();
        }

        // Whether its component left its node, after which it tells nothing.
        bool removed = false;

        core::Signal<const Agent3D::Arrival&> arrived{};
        core::Signal<const Crowd3D::LinkEntry&> linkReached{};
    };

    class Pool final : public nodes::ComponentPool {
      public:
        Pool(const AgentComponent3D& agentType, nodes3d::NodeTree3D& owner);
        ~Pool() override;

        Pool(const Pool&) = delete;
        Pool& operator=(const Pool&) = delete;

        [[nodiscard]] std::size_t size() const noexcept override {
            return agents.size();
        }
        void add(const nodes::Node& node) override;
        void remove(std::size_t index) override;
        [[nodiscard]] void* getValues(std::size_t index) noexcept override {
            return &agents[index]->settings;
        }
        [[nodiscard]] const void* getValues(std::size_t index) const noexcept override {
            return &agents[index]->settings;
        }

        // Throws `std::invalid_argument` for values out of their range.
        void apply(std::size_t index) override;

        // The copy goes where its original goes, with its filter.
        void copy(std::size_t index, const nodes::Node& node) override;
        void run(nodes::Phase phase, const Batch& batch) override;
        [[nodiscard]] bool isAnimating(std::span<const std::uint8_t> active) const override;

        [[nodiscard]] const std::shared_ptr<Agent>& at(std::size_t index) const noexcept {
            return agents[index];
        }

        // Finds the mesh that the agent walks, or null.
        [[nodiscard]] std::shared_ptr<const WorldMeshes3D::Place> findPlace(const Agent& agent) const;

      private:
        const AgentComponent3D& agentComponent;
        nodes3d::NodeTree3D& tree;
        std::vector<std::shared_ptr<Agent>> agents;
        core::Connection shifted;
    };

    // One component with the pool that holds it.
    struct Found {
        const Pool& pool;
        std::shared_ptr<Agent> agent;
    };

    // Registers the values of an agent in the types of the engine.
    AgentComponent3D(core::TypeRegistry& types, std::shared_ptr<const TreeMeshes3D> worlds);

    // Finds a component of this type. Throws as `nodes::ComponentStore::locate` does.
    [[nodiscard]] static Found find(const nodes::Component& component);

    // The crowd of an agent that joined one, or null. The crowd lives as long as the agent is in it.
    [[nodiscard]] static Crowd3D* findCrowd(const Agent& agent) noexcept {
        return agent.place ? agent.place->crowd.get() : nullptr;
    }

    // The options of a search of the mesh around the place of an agent, which reaches as far as the crowd places its agents.
    [[nodiscard]] static NavMesh3D::QueryOptions getQuery(const WorldMeshes3D::Place& place, const NavQueryFilter3D& filter) noexcept;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "agent3d";
    }
    [[nodiscard]] std::span<const nodes::Phase> getPhases() const noexcept override {
        return kPhases;
    }
    [[nodiscard]] std::span<const nodes::Dimension> getDimensions() const noexcept override {
        return kDimensions;
    }
    [[nodiscard]] std::span<const std::string> getEvents() const noexcept override {
        return nodes::ComponentEvents::getNames<Agent3D::Event>();
    }
    core::Connection listen(const nodes::Component& component, std::string_view event, nodes::ComponentEvents::Slot slot, nodes::ComponentEvents::Options options) const override;
    [[nodiscard]] std::unique_ptr<nodes::ComponentPool> createPool(nodes::NodeTree& tree) const override;

    // Tells the listeners what the agents of every tree did in the phase, once the pools ran, since a listener may change their components. A failure of a listener reaches the caller once every listener heard.
    void finishPhase(nodes::Phase phase, float seconds) const override;

  private:
    static constexpr std::array<nodes::Phase, 1> kPhases{nodes::Phase::Update};
    static constexpr std::array<nodes::Dimension, 1> kDimensions{nodes::Dimension::ThreeD};

    // How long an agent stands short of a target that no way reaches before its walk ends, in seconds, so a crowd that opens a way in between goes on.
    static constexpr float kStandingTime = 0.5F;

    // A node that lies farther than this from where its agent left it, in meters, was moved by the app.
    static constexpr float kMovedDistance = 1e-4F;

    // An agent turns its node only while it walks at least this share of its top speed, so one that is pushed around where it stands keeps its direction.
    static constexpr float kTurningSpeed = 0.1F;

    // The share of its radius that an agent comes closer to its target before it counts as closer.
    static constexpr float kCloser = 0.1F;

    // What an agent did in a phase, an arrival or a link that it reached.
    struct Notice {
        std::shared_ptr<Agent> agent{};
        std::optional<Agent3D::Arrival> arrival{};
        Crowd3D::LinkEntry link{};
    };

    static void leaveCrowd(Agent& agent);

    // Puts the agent into the crowd at its node, when the mesh is near.
    void join(const std::shared_ptr<Agent>& agent, const std::shared_ptr<const WorldMeshes3D::Place>& place) const;

    // Gives the crowd what the app changed since the last run, the place of its node among it. Returns whether the agent is still in it.
    [[nodiscard]] static bool update(Agent& agent);

    // Returns where the node of an agent stands for its crowd. A node that the app moves stands on the mesh under it up to the height of the agent, so a character that jumps keeps its agent.
    [[nodiscard]] static math::Vec3 getStand(const Agent& agent);

    // Takes the node where the agent is, turned toward its way.
    static void placeNode(Agent& agent, float deltaSeconds);

    // Ends the walk of an agent that reached its target, or that stands short of it for a while.
    void checkArrival(const std::shared_ptr<Agent>& agent, std::span<const std::shared_ptr<Agent>> agents, float deltaSeconds) const;

    // Whether an agent that comes no closer to its target stands beside one that holds it off there: one at rest on the target or in the ring around it, or, near the target, another one that is sent there and comes no closer either.
    [[nodiscard]] static bool isHeldOff(const Agent& agent, math::Vec3 target, std::span<const std::shared_ptr<Agent>> agents);
    void endWalk(const std::shared_ptr<Agent>& agent, bool partial) const;

    std::shared_ptr<const TreeMeshes3D> meshes;

    // The notices of the pools of one phase, whose storage the next one reuses. The pools run on the frame thread alone.
    std::unique_ptr<std::vector<Notice>> notices;
};

} // namespace haylen::navigation3d
