#pragma once

#include <array>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavLink3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/math/Random.hpp"

struct lua_State;

namespace haylen::lua::navigation3d {

// Reads the option tables of `haylen.navigation3d` and pushes the tables of its answers, with the names of their areas.
class NavigationOptions3D final {
  public:
    static constexpr std::array<std::string_view, 20> kSettingFields{"cellSize", "cellHeight", "agentHeight", "agentRadius", "agentMaxClimb", "agentMaxSlope", "regionMinArea", "regionMergeArea", "edgeMaxLength", "edgeMaxError", "polygonMaxVertices", "detailSampleDistance", "detailSampleMaxError", "partition", "tileSize", "filterLowObstacles", "filterLedges", "filterLowCeilings", "obstacles", "maxObstacles"};
    static constexpr std::array<std::string_view, 1> kBoundsField{"bounds"};
    static constexpr std::array<std::string_view, 5> kQueryFields{"filter", "searchExtents", "maxNodes", "maxPolygons", "maxPoints"};
    static constexpr std::array<std::string_view, 2> kRandomFields{"random", "seed"};
    static constexpr std::array<std::string_view, 4> kLinkFields{"radius", "bidirectional", "kind", "area"};
    static constexpr std::array<std::string_view, 6> kObstacleFields{"shape", "position", "radius", "height", "halfExtents", "yaw"};
    static constexpr std::array<std::string_view, 3> kCrowdFields{"maxAgents", "maxAgentRadius", "pathBudget"};
    static constexpr std::array<std::string_view, 2> kPlaceFields{"name", "origin"};
    static constexpr std::array<std::string_view, 3> kVolumeSettingFields{"cellSize", "agentRadius", "bounds"};
    static constexpr std::array<std::string_view, 4> kVolumeQueryFields{"filter", "searchExtents", "maxNodes", "smooth"};
    static constexpr std::array<std::string_view, 1> kPositionField{"position"};
    static constexpr std::array<std::string_view, 16> kAgentFields{"radius", "height", "maxSpeed", "maxAcceleration", "collisionRange", "pathOptimizationRange", "separationWeight", "avoidance", "anticipateTurns", "optimizeVisibility", "optimizeTopology", "separation", "filter", "linkTraversal", "jumpHeight", "climbSpeed"};

    [[nodiscard]] static haylen::navigation3d::NavMeshSettings3D readSettings(lua_State* L, int index, std::span<const std::string_view> extra = {});
    [[nodiscard]] static haylen::navigation3d::NavMesh3D::QueryOptions readQuery(lua_State* L, int index, std::initializer_list<std::span<const std::string_view>> extras = {});

    // Reads the generator of a random pick: the `random` of the options, which advances, or a new one from their `seed`, 0 by default.
    [[nodiscard]] static haylen::math::Random& readRandom(lua_State* L, int index, haylen::math::Random& own);
    [[nodiscard]] static haylen::navigation3d::NavLink3D readLink(lua_State* L, int start, int end, int options);
    [[nodiscard]] static haylen::navigation3d::NavObstacle3D readObstacle(lua_State* L, int index);
    [[nodiscard]] static haylen::navigation3d::Crowd3D::Options readCrowd(lua_State* L, int index, std::span<const std::string_view> extra = {});
    [[nodiscard]] static haylen::navigation3d::NavVolume3D::Settings readVolumeSettings(lua_State* L, int index, std::span<const std::string_view> extra = {});
    [[nodiscard]] static haylen::navigation3d::NavVolume3D::QueryOptions readVolumeQuery(lua_State* L, int index, std::initializer_list<std::span<const std::string_view>> extras = {});

    static void pushLocation(lua_State* L, const haylen::navigation3d::NavMesh3D& mesh, const std::optional<haylen::navigation3d::NavMesh3D::Location>& location);
    static void pushLink(lua_State* L, const haylen::navigation3d::NavLink3D& link);
    static void pushObstacle(lua_State* L, const haylen::navigation3d::NavObstacle3D& obstacle);
    static void pushSettings(lua_State* L, const haylen::navigation3d::NavMeshSettings3D& settings);
    static void pushAreaName(lua_State* L, const haylen::navigation3d::NavMesh3D& mesh, std::uint8_t area);
    static void pushVolumeSettings(lua_State* L, const haylen::navigation3d::NavVolume3D::Settings& settings);
};

} // namespace haylen::lua::navigation3d
