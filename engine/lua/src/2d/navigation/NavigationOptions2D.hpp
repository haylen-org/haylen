#pragma once

#include <array>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/math/Random.hpp"

struct lua_State;

namespace haylen::lua::navigation2d {

// Reads the option tables of `haylen.navigation2d` and pushes the tables of its answers, with the names of their areas.
class NavigationOptions2D final {
  public:
    static constexpr std::array<std::string_view, 3> kSettingFields{"tileSize", "maxObstacles", "bounds"};
    static constexpr std::array<std::string_view, 6> kQueryFields{"filter", "searchExtents", "maxNodes", "maxPolygons", "maxPoints", "radius"};
    static constexpr std::array<std::string_view, 2> kRandomFields{"random", "seed"};
    static constexpr std::array<std::string_view, 4> kLinkFields{"radius", "bidirectional", "kind", "area"};
    static constexpr std::array<std::string_view, 6> kObstacleFields{"shape", "position", "radius", "halfExtents", "rotation", "points"};
    static constexpr std::array<std::string_view, 3> kCrowdFields{"maxAgents", "maxAgentRadius", "pathBudget"};
    static constexpr std::array<std::string_view, 1> kNameField{"name"};
    static constexpr std::array<std::string_view, 1> kPositionField{"position"};
    static constexpr std::array<std::string_view, 14> kAgentFields{"radius", "maxSpeed", "maxAcceleration", "collisionRange", "pathOptimizationRange", "separationWeight", "avoidance", "anticipateTurns", "optimizeVisibility", "optimizeTopology", "separation", "filter", "linkTraversal", "climbSpeed"};

    [[nodiscard]] static haylen::navigation2d::NavMeshSettings2D readSettings(lua_State* L, int index, std::span<const std::string_view> extra = {});
    [[nodiscard]] static haylen::navigation2d::NavMesh2D::QueryOptions readQuery(lua_State* L, int index, std::initializer_list<std::span<const std::string_view>> extras = {});

    // Reads the generator of a random pick: the `random` of the options, which advances, or a new one from their `seed`, 0 by default.
    [[nodiscard]] static haylen::math::Random& readRandom(lua_State* L, int index, haylen::math::Random& own);
    [[nodiscard]] static haylen::navigation2d::NavLink2D readLink(lua_State* L, int start, int end, int options);
    [[nodiscard]] static haylen::navigation2d::NavObstacle2D readObstacle(lua_State* L, int index);
    [[nodiscard]] static haylen::navigation2d::Crowd2D::Options readCrowd(lua_State* L, int index, std::span<const std::string_view> extra = {});

    static void pushLocation(lua_State* L, const haylen::navigation2d::NavMesh2D& mesh, const std::optional<haylen::navigation2d::NavMesh2D::Location>& location);
    static void pushLink(lua_State* L, const haylen::navigation2d::NavLink2D& link);
    static void pushObstacle(lua_State* L, const haylen::navigation2d::NavObstacle2D& obstacle);
    static void pushSettings(lua_State* L, const haylen::navigation2d::NavMeshSettings2D& settings);
    static void pushAreaName(lua_State* L, const std::vector<std::string>& areas, std::uint8_t area);
};

} // namespace haylen::lua::navigation2d
