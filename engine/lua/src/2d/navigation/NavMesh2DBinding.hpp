#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

template <> struct Type<haylen::navigation2d::NavMesh2D> {
    static constexpr const char* kName = "haylen.NavMesh2D";
    using Storage = std::shared_ptr<haylen::navigation2d::NavMesh2D>;
};

} // namespace haylen::lua

namespace haylen::lua::navigation2d {

// Installs the `NavMesh2D` class: the queries of a navigation mesh, its obstacles and links, the rebuild of its tiles and its bytes.
class NavMesh2DBinding final {
  public:
    static void install(lua_State* L);

    // Pushes a mesh that the plugin of 2D navigation follows, so its tiles rebuild in the frames that come.
    static void push(lua_State* L, std::shared_ptr<haylen::navigation2d::NavMesh2D> mesh);

    // Builds with `buildNavMesh(geometry[, settings])` and `buildNavMeshAsync(geometry[, settings])`, whose settings also take `owner` and `cancel`, and reads bytes with `decodeNavMesh(bytes[, name])`.
    static int build(lua_State* L);
    static int buildAsync(lua_State* L);
    static int decode(lua_State* L);

    // Returns what a backend offers, for the function `capabilities` of the module.
    static int backendCapabilities(lua_State* L);

  private:
    // Pushes the capabilities of a backend as a table of booleans by their names.
    static void pushCapabilities(lua_State* L, const haylen::navigation2d::NavigationCapabilities2D& capabilities);
    [[nodiscard]] static haylen::navigation2d::NavMesh2D& check(lua_State* L);

    // The backend that new meshes take, which the plugin of 2D navigation selects.
    [[nodiscard]] static std::shared_ptr<haylen::navigation2d::Backend2D> getBackend(lua_State* L);
    static void settleBuild(haylen::core::Engine& engine, const lua::Promise& promise, haylen::core::Result<haylen::navigation2d::NavMesh2D> result);
    static int pushUpdated(lua_State* L, int options, std::string_view function);

    static int findNearest(lua_State* L);
    static int findPath(lua_State* L);
    static int raycast(lua_State* L);
    static int moveAlongSurface(lua_State* L);
    static int findDistanceToWall(lua_State* L);
    static int findRandomPoint(lua_State* L);
    static int findRandomPointAround(lua_State* L);
    static int newFilter(lua_State* L);
    static int area(lua_State* L);
    static int addObstacle(lua_State* L);
    static int setObstacle(lua_State* L);
    static int removeObstacle(lua_State* L);
    static int obstacle(lua_State* L);
    static int addLink(lua_State* L);
    static int removeLink(lua_State* L);
    static int link(lua_State* L);
    static int rebuildAsync(lua_State* L);
    static int updatedAsync(lua_State* L);
    static int encode(lua_State* L);
    static int triangles(lua_State* L);
    static int tileCount(lua_State* L);
    static int polygonCount(lua_State* L);
    static int obstacleCount(lua_State* L);
    static int linkCount(lua_State* L);
    static int areas(lua_State* L);
    static int bounds(lua_State* L);
    static int settings(lua_State* L);
    static int capabilities(lua_State* L);
    static int upToDate(lua_State* L);
    static int pendingTiles(lua_State* L);
};

} // namespace haylen::lua::navigation2d
