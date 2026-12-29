#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "2d/navigation/delaunay/NavMeshQuery2D.hpp"
#include "2d/navigation/delaunay/NavMeshState2D.hpp"
#include "haylen/2d/navigation/Avoidance2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "navigation/ProximityGrid.hpp"

namespace haylen::navigation2d::delaunay {

// What a crowd owns: its agents in fixed slots with their paths and neighbors, the filters they name, the queue of their path requests, the grid that finds the neighbors, the avoidance that keeps them apart and the buffers of its queries of the mesh.
struct CrowdState2D {
    // How long an agent follows its path before it plans it again, so it takes a shorter way that opened, or a way around what closed.
    static constexpr float kTopologyInterval = 1.0F;

    // An agent reaches a corner of its path within this share of its radius.
    static constexpr float kCornerReach = 0.5F;

    // An agent slows down to stop on its target over this many times its radius.
    static constexpr float kSlowDown = 2.0F;

    // The neighbors that each level of avoidance looks at.
    static constexpr std::array<std::size_t, 4> kNeighbors{0, 4, 8, 16};

    // The closest neighbors that the separation and the push apart of an agent look at.
    static constexpr std::size_t kMaxNeighbors = 6;

    // The cells of the grid that finds neighbors are this many times the largest radius wide.
    static constexpr float kGridCellRadii = 3.0F;

    // Agents that overlap move this share of the overlap apart in each of the passes of a step.
    static constexpr float kCollisionResolve = 0.7F;
    static constexpr int kCollisionIterations = 4;

    // Two agents closer than this share of their radii stand on the same spot, so they part to the sides of their way.
    static constexpr float kSameSpot = 1e-4F;

    // The phases of a step that touch only their own agent run spread over the job system in chunks of at least this many agents.
    static constexpr std::size_t kGrainSize = 64;

    enum class Target : std::uint8_t {
        None,
        Waiting,
        Valid,
        Failed,
        Velocity,
    };

    // The crossing of a link from its start to its end, and a manual crossing waits at the start.
    struct Crossing {
        bool active = false;
        bool waiting = false;
        math::Vec2 start;
        math::Vec2 end;
        float time = 0.0F;
        float duration = 0.0F;
    };

    struct Agent {
        bool active = false;
        bool queued = false;
        std::uint16_t generation = 0;
        Crowd2D::AgentOptions options;
        Crowd2D::AgentState state = Crowd2D::AgentState::Invalid;
        Target target = Target::None;
        math::Vec2 position;
        math::Vec2 velocity;
        math::Vec2 desired;
        math::Vec2 requested;
        math::Vec2 targetPoint;
        math::Vec2 start;
        math::Vec2 displacement;
        std::vector<navigation::ProximityGrid::Neighbor> neighbors;
        NavMesh2D::Path path;
        std::size_t corner = 0;
        float topologyTime = 0.0F;

        // The version of the graph that the path was planned on.
        std::uint64_t graphVersion = 0;
        Avoidance2D::AgentId avoidanceId = 0;
        Crossing crossing;
    };

    std::shared_ptr<NavMeshState2D> mesh;
    Crowd2D::Options options;
    math::Vec2 placementExtents;
    std::vector<Agent> agents;
    std::vector<Crowd2D::AgentId> ids;
    std::vector<std::size_t> active;
    std::vector<NavQueryFilter2D> filters;
    std::vector<std::size_t> requests;
    std::size_t nextRequest = 0;
    NavMeshQuery2D query;
    navigation::ProximityGrid grid;
    Avoidance2D avoidance;
    std::vector<Crowd2D::LinkEntry> linkEntries;

    CrowdState2D(std::shared_ptr<NavMeshState2D> navMesh, const Crowd2D::Options& crowdOptions);

    [[nodiscard]] static Crowd2D::AgentId makeId(std::size_t slot, std::uint16_t generation) noexcept {
        return (static_cast<Crowd2D::AgentId>(generation) << 16U) | static_cast<Crowd2D::AgentId>(slot);
    }
    [[nodiscard]] std::optional<std::size_t> findSlot(Crowd2D::AgentId id) const noexcept;
    [[nodiscard]] std::size_t requireSlot(Crowd2D::AgentId id) const;
    [[nodiscard]] NavMesh2D::QueryOptions getQuery(const Agent& agent) const noexcept;

    void rebuildIds();

    // Adds the agent to the avoidance with its values, its position and its velocity.
    void avoid(Agent& agent);
    void requestPath(std::size_t slot);
    [[nodiscard]] std::optional<NavMesh2D::Location> place(const Agent& agent, math::Vec2 point);

    // Whether the straight way between the points stays on the mesh that the agent walks, however close to a wall.
    [[nodiscard]] bool isOpenWay(const Agent& agent, math::Vec2 from, math::Vec2 to);

    [[nodiscard]] std::uint32_t getSlot(const Agent& agent) const noexcept {
        return static_cast<std::uint32_t>(&agent - agents.data());
    }

    // Runs the phase for every active agent, spread over the job system when there is one, since the phase touches only its own agent.
    void forEachAgent(core::JobSystem* jobs, void (CrowdState2D::*phase)(Agent&));

    void planPaths();
    void followPath(std::size_t slot, float deltaSeconds);
    void sortAgents();
    void findNeighbors(Agent& agent);
    void addSeparation(Agent& agent);
    void integrate(Agent& agent, float deltaSeconds);
    void separate(Agent& agent);
    void displace(Agent& agent);
    void constrain(Agent& agent);
    void crossLink(Agent& agent, float deltaSeconds);
};

} // namespace haylen::navigation2d::delaunay
