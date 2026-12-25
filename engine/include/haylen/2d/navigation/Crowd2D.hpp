#pragma once

#include <algorithm>
#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::core {
class JobSystem;
template <typename T> class TypeBuilder;
} // namespace haylen::core

namespace haylen::debug {
class DebugDrawClient;
}

namespace haylen::navigation2d {

class CrowdBackend2D;

// Many agents that walk a navigation mesh of 2D together: each one follows a path for its radius toward its target, which path requests plan within a budget of each step, steers around the corners ahead, keeps clear of the other agents with optimal reciprocal collision avoidance, pushes apart from the agents it still overlaps, stays on the mesh, and crosses the links on its way by their kind. A grid of cells finds the closest neighbors of every agent, so a step grows with the agents times their neighbors. Every agent is allocated when the crowd is made, so a step allocates no more as agents move once their paths have grown. The work of the agents spreads over the job system, and a step gives the same result whatever the number of threads. Agents are named by ids that are never reused while the crowd lives. The crowd checks every value and hands it to the part that the backend of its mesh made for it.
class Crowd2D final : public std::enable_shared_from_this<Crowd2D> {
  public:
    using AgentId = std::uint32_t;

    enum class AgentState : std::uint8_t {
        Walking,
        OnLink,
        Invalid,
    };

    // How many neighbors an agent avoids: `None` walks straight at them, and each level above avoids more of the closest ones.
    enum class Avoidance : std::uint8_t {
        None,
        Low,
        Medium,
        High,
    };

    // How an agent crosses a link. `Automatic` crosses it by its kind: a teleport at once, a jump at the speed of the agent and a ladder at `climbSpeed`. `Manual` stops the agent at the start of the link until the app calls `completeLink`, such as after an animation.
    enum class LinkTraversal : std::uint8_t {
        Automatic,
        Manual,
    };

    // The `maxAgents` that the crowd holds at once and the largest radius among them, which sizes the cells of the grid that finds neighbors, and how many triangles the path requests of all agents visit in each step at most, where the request that passes the budget still finishes.
    struct Options {
        std::size_t maxAgents = 256;
        float maxAgentRadius = 32.0F;
        std::size_t pathBudget = 4096;
    };

    // An agent: where it starts, its size, its speed and acceleration in units of the world per second, how far it looks for agents, how far ahead it shortens its path, and how it steers. A `collisionRange` or `pathOptimizationRange` of zero takes 12 and 30 times the radius. The `filter` is a filter that `addFilter` added, 0 for the default one.
    struct AgentOptions {
        math::Vec2 position;
        float radius = 16.0F;
        float maxSpeed = 120.0F;
        float maxAcceleration = 600.0F;
        float collisionRange = 0.0F;
        float pathOptimizationRange = 0.0F;
        float separationWeight = 2.0F;
        Avoidance avoidance = Avoidance::High;
        bool anticipateTurns = true;
        bool optimizeVisibility = true;
        bool optimizeTopology = true;
        bool separation = false;
        std::size_t filter = 0;
        LinkTraversal linkTraversal = LinkTraversal::Automatic;
        float climbSpeed = 60.0F;

        // Throws `std::invalid_argument` for a number out of its range.
        void check() const;
    };

    // An agent that reached a link in the last step, with the link and its ends.
    struct LinkEntry {
        AgentId agent = 0;
        std::uint32_t link = 0;
        NavLink2D::Kind kind = NavLink2D::Kind::Jump;
        math::Vec2 start;
        math::Vec2 end;
    };

    static constexpr std::size_t kMaxAgents = 65535;
    static constexpr std::size_t kMaxFilters = 16;
    static constexpr std::size_t kMaxPathPoints = 256;

    // Describes the type for the type registry, whose objects plugins and scripts hand to each other.
    static void describe(core::TypeBuilder<Crowd2D>& type);

    // Throws `std::invalid_argument` for options out of their range.
    Crowd2D(const NavMesh2D& mesh, const Options& options = kDefaultOptions);
    ~Crowd2D();

    Crowd2D(const Crowd2D&) = delete;
    Crowd2D& operator=(const Crowd2D&) = delete;

    // Adds a filter that agents name by the index it returns, or replaces one. Throws `std::invalid_argument` past 16 filters or for an index that no filter has.
    std::size_t addFilter(const NavQueryFilter2D& filter);
    void setFilter(std::size_t index, const NavQueryFilter2D& filter);

    // The index of the filter of the crowd that equals this one, which it adds when none does, so agents that walk alike share one. Once the crowd holds 16 filters, a new one takes the place of one that this function added and that no agent walks by any more. Throws `std::invalid_argument` when agents walk by all of them.
    std::size_t shareFilter(const NavQueryFilter2D& filter);

    // The filters by their indices, the default one first.
    [[nodiscard]] const std::vector<NavQueryFilter2D>& getFilters() const noexcept {
        return filters;
    }

    // Places the agent at the point of the mesh closest to its position, or leaves it `Invalid` when the mesh is not near. Throws `std::invalid_argument` for a full crowd or options out of their range.
    AgentId addAgent(const AgentOptions& options);

    // Gives the agent new values where it is, while it keeps its position, its velocity, its target and its path, which it plans again only for another radius or filter. The `position` of the options is not read. Throws `std::invalid_argument` for options out of their range.
    void setAgent(AgentId id, const AgentOptions& options);

    // The values that the agent was added with or that `setAgent` gave it last, with the position it was added at.
    [[nodiscard]] const AgentOptions& getAgentOptions(AgentId id) const;
    bool removeAgent(AgentId id);
    [[nodiscard]] bool hasAgent(AgentId id) const noexcept;
    [[nodiscard]] std::size_t getAgentCount() const noexcept;

    // The names of the areas of its mesh from area 1 on, which the filters of the crowd speak of.
    [[nodiscard]] const std::vector<std::string>& getAreas() const noexcept {
        return areas;
    }

    // The ids of the agents in the order that the bulk reads and writes use, which changes only when an agent is added or removed.
    [[nodiscard]] const std::vector<AgentId>& getAgents() const noexcept;

    // Sends the agent to a point, which snaps to the mesh near it. Returns false when no triangle is near the point.
    bool setTarget(AgentId id, math::Vec2 target);
    void setVelocity(AgentId id, math::Vec2 velocity);
    void clearTarget(AgentId id);

    // Moves the agent to the point of the mesh closest to the position at once. An agent that gets there over the mesh within its `pathOptimizationRange` keeps its velocity and its path, such as one that follows a character of physics, and any other one starts from rest and plans its target again from there. Returns false when no triangle is near the point.
    bool setPosition(AgentId id, math::Vec2 position);

    // Lets an agent that waits at the start of a link with `Manual` traversal go on from its end.
    bool completeLink(AgentId id);

    void step(float deltaSeconds, core::JobSystem* jobs = nullptr);

    [[nodiscard]] math::Vec2 getPosition(AgentId id) const;
    [[nodiscard]] math::Vec2 getVelocity(AgentId id) const;
    [[nodiscard]] AgentState getState(AgentId id) const;

    // Tells whether the agent has a target and the path to it ends short of it, because the target is cut off from the agent.
    [[nodiscard]] bool isPartial(AgentId id) const;
    [[nodiscard]] std::optional<math::Vec2> getTarget(AgentId id) const;

    // These write two numbers for each agent in the order of `getAgents`, and read two numbers for each one, from the span on.
    void readPositions(std::span<float> values) const;
    void readVelocities(std::span<float> values) const;
    void setTargets(std::span<const float> values);

    [[nodiscard]] const std::vector<LinkEntry>& getLinkEntries() const noexcept;

    // Whether `debugDraw` draws, which it does unless the backend of the mesh is one of the plugin contract that names no `debugDrawing`.
    [[nodiscard]] bool isDrawn() const noexcept {
        return drawn;
    }

    // Draws every agent as a circle of its radius in the color of its state, its velocity, and the path ahead of it up to the cross of its target, which a partial path draws in red, through a debug drawing of a canvas of 2D.
    void debugDraw(const debug::DebugDrawClient& target) const;

    static const Options kDefaultOptions;

  private:
    // Throws `std::invalid_argument` for an agent that the crowd does not hold.
    void requireAgent(AgentId id) const;

    // Throws `std::invalid_argument` for values of an agent out of their range.
    void requireOptions(const AgentOptions& value) const;

    // Gives the ranges of zero their share of the radius, so the backend receives every range.
    [[nodiscard]] static AgentOptions resolve(const AgentOptions& value) noexcept;

    Options options;
    std::vector<std::string> areas;
    // Whether the backend of its mesh draws a debug view.
    bool drawn = false;
    std::vector<NavQueryFilter2D> filters{NavQueryFilter2D{}};
    std::bitset<kMaxFilters> shared;
    std::unordered_map<AgentId, AgentOptions> agents;
    std::unique_ptr<CrowdBackend2D> backend;
};

} // namespace haylen::navigation2d

namespace haylen::core {

template <> struct EnumNames<navigation2d::Crowd2D::AgentState> : EnumTable<navigation2d::Crowd2D::AgentState> {
    static constexpr std::array<Entry, 3> kNames{{{"walking", Value::Walking}, {"onLink", Value::OnLink}, {"invalid", Value::Invalid}}};
};

template <> struct EnumNames<navigation2d::Crowd2D::Avoidance> : EnumTable<navigation2d::Crowd2D::Avoidance> {
    static constexpr std::array<Entry, 4> kNames{{{"none", Value::None}, {"low", Value::Low}, {"medium", Value::Medium}, {"high", Value::High}}};
};

template <> struct EnumNames<navigation2d::Crowd2D::LinkTraversal> : EnumTable<navigation2d::Crowd2D::LinkTraversal> {
    static constexpr std::array<Entry, 2> kNames{{{"automatic", Value::Automatic}, {"manual", Value::Manual}}};
};

} // namespace haylen::core
