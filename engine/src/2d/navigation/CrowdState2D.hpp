#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "2d/navigation/NavMeshQuery2D.hpp"
#include "2d/navigation/NavMeshState2D.hpp"
#include "haylen/2d/navigation/Avoidance2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"

namespace haylen::navigation2d {

// What a crowd owns: its agents in fixed slots with their paths, the filters they name, the queue of their path requests, the avoidance that keeps them apart and the buffers of its queries of the mesh.
struct Crowd2D::State {
    // How long an agent follows its path before it plans it again, so it takes a shorter way that opened.
    static constexpr float kTopologyInterval = 1.0F;

    // An agent reaches a corner of its path within this share of its radius.
    static constexpr float kCornerReach = 0.5F;

    // An agent slows down to stop on its target over this many times its radius.
    static constexpr float kSlowDown = 2.0F;

    // The neighbors that each level of avoidance looks at.
    static constexpr std::array<std::size_t, 4> kNeighbors{0, 4, 8, 16};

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
        AgentOptions options;
        AgentState state = AgentState::Invalid;
        Target target = Target::None;
        math::Vec2 position;
        math::Vec2 velocity;
        math::Vec2 desired;
        math::Vec2 requested;
        math::Vec2 targetPoint;
        NavMesh2D::Path path;
        std::size_t corner = 0;
        float topologyTime = 0.0F;
        Avoidance2D::AgentId avoidanceId = 0;
        Crossing crossing;
    };

    std::shared_ptr<NavMesh2D::State> mesh;
    Options options;
    math::Vec2 placementExtents;
    std::vector<Agent> agents;
    std::vector<AgentId> ids;
    std::vector<std::size_t> active;
    std::vector<NavQueryFilter2D> filters;
    std::vector<std::size_t> requests;
    std::size_t nextRequest = 0;
    NavMeshQuery2D query;
    Avoidance2D avoidance;
    std::vector<LinkEntry> linkEntries;

    State(const NavMesh2D& navMesh, const Options& crowdOptions);

    [[nodiscard]] static AgentId makeId(std::size_t slot, std::uint16_t generation) noexcept {
        return (static_cast<AgentId>(generation) << 16U) | static_cast<AgentId>(slot);
    }
    [[nodiscard]] std::optional<std::size_t> findSlot(AgentId id) const noexcept;
    [[nodiscard]] std::size_t requireSlot(AgentId id) const;
    [[nodiscard]] NavMesh2D::QueryOptions getQuery(const Agent& agent) const noexcept;

    void validate(const AgentOptions& agentOptions) const;
    void rebuildIds();
    void requestPath(std::size_t slot);
    [[nodiscard]] std::optional<NavMesh2D::Location> place(const Agent& agent, math::Vec2 point);

    void planPaths();
    void followPath(std::size_t slot, float deltaSeconds);
    void separate(Agent& agent);
    void integrate(Agent& agent, float deltaSeconds);
    void crossLink(Agent& agent, float deltaSeconds);
};

} // namespace haylen::navigation2d
