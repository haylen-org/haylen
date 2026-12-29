#pragma once

#include <DetourLocalBoundary.h>
#include <DetourNavMeshQuery.h>
#include <DetourObstacleAvoidance.h>
#include <DetourPathCorridor.h>
#include <DetourPathQueue.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

#include "3d/navigation/recast/AreaFilter3D.hpp"
#include "3d/navigation/recast/NavMeshState3D.hpp"
#include "3d/navigation/recast/NearestPolygon3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "navigation/ProximityGrid.hpp"

namespace haylen::navigation3d::recast {

// What a crowd owns: its agents in fixed slots, the filters they name, the proximity grid that finds neighbors, the path queue that plans long paths within the budget of a step, and one query of the mesh and of avoidance for each thread that steps agents.
struct CrowdState3D {
    static constexpr std::size_t kMaxNeighbors = 6;
    static constexpr std::size_t kMaxCorners = 4;
    static constexpr std::size_t kLocalNodes = 512;
    static constexpr std::size_t kQueueNodes = 4096;
    static constexpr std::size_t kQueuedAgents = 8;
    static constexpr std::size_t kQuickIterations = 20;
    static constexpr std::size_t kQuickPolygons = 32;
    static constexpr std::size_t kGrainSize = 32;
    static constexpr std::size_t kMaxPathBudget = std::size_t{1} << 30U;
    static constexpr int kLookAhead = 10;
    static constexpr float kReplanDelay = 1.0F;
    static constexpr float kTopologyInterval = 0.5F;
    static constexpr float kEasingRadii = 2.0F;
    static constexpr float kCollisionResolve = 0.7F;
    static constexpr int kCollisionIterations = 4;

    // The cells of the grid that finds neighbors are this many times the largest radius wide.
    static constexpr float kGridCellRadii = 3.0F;

    // How far the request of a target gets at once before the rest of its path goes to the queue.
    enum class Target : std::uint8_t {
        None,
        Requesting,
        WaitingForQueue,
        WaitingForPath,
        Valid,
        Failed,
        Velocity,
    };

    // The crossing of a link: the agent first walks to its start and then crosses it, and a manual crossing waits at the start.
    struct Crossing {
        bool active = false;
        bool waiting = false;
        std::array<float, 3> from{};
        std::array<float, 3> start{};
        std::array<float, 3> end{};
        dtPolyRef polygon = 0;
        float time = 0.0F;
        float approach = 0.0F;
        float duration = 0.0F;
        NavLink3D::Kind kind = NavLink3D::Kind::Jump;
    };

    struct Agent {
        bool active = false;
        std::uint16_t generation = 0;
        Crowd3D::AgentOptions options;
        Crowd3D::AgentState state = Crowd3D::AgentState::Invalid;
        Target target = Target::None;
        dtPathCorridor corridor;
        dtLocalBoundary boundary;
        std::array<float, 3> position{};
        std::array<float, 3> velocity{};
        std::array<float, 3> desired{};
        std::array<float, 3> planned{};
        std::array<float, 3> displacement{};
        float desiredSpeed = 0.0F;
        std::vector<navigation::ProximityGrid::Neighbor> neighbors;
        std::array<float, kMaxCorners * 3> corners{};
        std::array<unsigned char, kMaxCorners> cornerFlags{};
        std::array<dtPolyRef, kMaxCorners> cornerPolygons{};
        std::size_t cornerCount = 0;
        dtPolyRef targetPolygon = 0;
        std::array<float, 3> targetPosition{};
        dtPathQueueRef pathRequest = DT_PATHQ_INVALID;
        bool replan = false;
        bool partial = false;
        float replanTime = 0.0F;
        float topologyTime = 0.0F;
        Crossing crossing;
    };

    // The queries that one thread uses while it steps a share of the agents.
    struct Workspace {
        std::unique_ptr<dtNavMeshQuery, decltype(&dtFreeNavMeshQuery)> query{nullptr, &dtFreeNavMeshQuery};
        std::unique_ptr<dtObstacleAvoidanceQuery, decltype(&dtFreeObstacleAvoidanceQuery)> avoidance{nullptr, &dtFreeObstacleAvoidanceQuery};
    };

    using Phase = void (CrowdState3D::*)(Agent& agent, Workspace& workspace, float deltaSeconds);

    std::shared_ptr<NavMeshState3D> mesh;
    Crowd3D::Options options;
    math::Vec3 placementExtents;
    std::vector<Agent> agents;
    std::vector<Crowd3D::AgentId> ids;
    std::vector<std::size_t> active;
    std::vector<AreaFilter3D> filters;
    navigation::ProximityGrid grid;
    dtPathQueue pathQueue;
    std::vector<dtPolyRef> pathResult;
    std::vector<Workspace> workspaces;
    std::vector<std::size_t> freeWorkspaces;
    std::mutex workspaceMutex;
    std::vector<Crowd3D::LinkEntry> linkEntries;
    std::array<dtObstacleAvoidanceParams, 4> avoidance{};

    CrowdState3D(std::shared_ptr<NavMeshState3D> navMesh, const Crowd3D::Options& crowdOptions);

    [[nodiscard]] static Crowd3D::AgentId makeId(std::size_t slot, std::uint16_t generation) noexcept {
        return (static_cast<Crowd3D::AgentId>(generation) << 16U) | static_cast<Crowd3D::AgentId>(slot);
    }
    [[nodiscard]] std::optional<std::size_t> findSlot(Crowd3D::AgentId id) const noexcept;
    [[nodiscard]] std::size_t requireSlot(Crowd3D::AgentId id) const;
    [[nodiscard]] Workspace& getMainWorkspace() noexcept {
        return workspaces.front();
    }
    [[nodiscard]] const AreaFilter3D& getFilter(const Agent& agent) const noexcept {
        return filters[agent.options.filter];
    }

    // The place of the mesh closest to a point where an agent stands, near enough for the largest agent of the crowd.
    [[nodiscard]] NearestPolygon3D::Result findPlace(const dtNavMeshQuery& query, math::Vec3 point, const AreaFilter3D& filter) const {
        return NearestPolygon3D::find(query, mesh->grid, point, placementExtents, filter);
    }

    // Gives the crowd a workspace for each thread that may step agents at once.
    void addWorkspaces(std::size_t count);
    void rebuildIds();
    void requestTarget(Agent& agent, dtPolyRef polygon, const std::array<float, 3>& position, bool replan);

    // Leaves the agent without a target, so it slows down and stands.
    static void clearTarget(Agent& agent) noexcept;

    // Runs a phase for every active agent, spread over the job system with a workspace for each share.
    void forEachAgent(core::JobSystem* jobs, Phase phase, float deltaSeconds);
    void runShare(std::size_t begin, std::size_t end, Phase phase, float deltaSeconds);

    void checkPath(Agent& agent, Workspace& workspace, float deltaSeconds);
    void updateRequests();
    void optimizeTopology(float deltaSeconds);

    // Sorts the active agents into the grid that finds their neighbors.
    void sortAgents();
    void findNeighbors(Agent& agent, Workspace& workspace, float deltaSeconds);
    void findCorners(Agent& agent, Workspace& workspace, float deltaSeconds);
    void enterLinks();

    // Whether nothing but a straight line over the mesh lies between the agent and the end of its path.
    [[nodiscard]] static bool isOnLastStraight(const Agent& agent) noexcept;

    // The way that is left along the corners ahead, or nothing while they do not reach the end of the path.
    [[nodiscard]] static std::optional<float> getEndDistance(const Agent& agent) noexcept;

    void steer(Agent& agent, Workspace& workspace, float deltaSeconds);
    void plan(Agent& agent, Workspace& workspace, float deltaSeconds);
    void integrate(Agent& agent, Workspace& workspace, float deltaSeconds);
    void separate(Agent& agent, Workspace& workspace, float deltaSeconds);
    void displace(Agent& agent, Workspace& workspace, float deltaSeconds);
    void constrain(Agent& agent, Workspace& workspace, float deltaSeconds);
    void crossLinks(float deltaSeconds);
};

} // namespace haylen::navigation3d::recast
