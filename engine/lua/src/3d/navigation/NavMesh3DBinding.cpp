#include "3d/navigation/NavMesh3DBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/navigation/NavQueryFilter3DBinding.hpp"
#include "3d/navigation/NavigationOptions3D.hpp"
#include "3d/navigation/SourceGeometry3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "math/Geometry3DBinding.hpp"

namespace haylen::lua::navigation3d {

haylen::navigation3d::NavMesh3D& NavMesh3DBinding::check(lua_State* L) {
    return lua::Userdata::check<haylen::navigation3d::NavMesh3D>(L, 1);
}

std::shared_ptr<haylen::navigation3d::Backend3D> NavMesh3DBinding::getBackend(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::navigation3d::Navigation3DPlugin>().getBackends().getSelected();
}

void NavMesh3DBinding::push(lua_State* L, std::shared_ptr<haylen::navigation3d::NavMesh3D> mesh) {
    lua::Runtime::getEngine(L).getService<haylen::navigation3d::Navigation3DPlugin>().track(mesh);
    lua::Userdata::emplace<haylen::navigation3d::NavMesh3D>(L, std::move(mesh));
}

int NavMesh3DBinding::build(lua_State* L) {
    const haylen::navigation3d::SourceGeometry3D& geometry = lua::Userdata::check<haylen::navigation3d::SourceGeometry3D>(L, 1);
    const haylen::navigation3d::NavMeshSettings3D settings = NavigationOptions3D::readSettings(L, 2);
    const std::shared_ptr<haylen::navigation3d::Backend3D> backend = getBackend(L);
    push(L, std::make_shared<haylen::navigation3d::NavMesh3D>(haylen::navigation3d::NavMesh3D::build(*backend, geometry, settings)));
    return 1;
}

// The bake reads a copy of the geometry, so the app may change its geometry while the bake runs.
int NavMesh3DBinding::buildAsync(lua_State* L) {
    const haylen::navigation3d::SourceGeometry3D& geometry = lua::Userdata::check<haylen::navigation3d::SourceGeometry3D>(L, 1);
    const haylen::navigation3d::NavMeshSettings3D settings = NavigationOptions3D::readSettings(L, 2, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::shared_ptr<haylen::navigation3d::Backend3D> backend = getBackend(L);
    const lua::Promise promise(engine);

    // clang-format off
    haylen::navigation3d::NavMesh3D::buildAsync(engine.getJobs(), *backend, std::make_shared<const haylen::navigation3d::SourceGeometry3D>(geometry), settings, [&engine, promise](haylen::core::Result<haylen::navigation3d::NavMesh3D> result) {
        settleBuild(engine, promise, std::move(result));
    });
    // clang-format on
    promise.tie(L, 2, "navigation3d.buildNavMeshAsync");
    promise.push(L);
    return 1;
}

// Every coroutine that awaits the bake receives the same mesh.
void NavMesh3DBinding::settleBuild(haylen::core::Engine& engine, const lua::Promise& promise, haylen::core::Result<haylen::navigation3d::NavMesh3D> result) {
    if (!result.isOk()) {
        promise.reject(std::move(result).getFailure());
        return;
    }

    auto mesh = std::make_shared<haylen::navigation3d::NavMesh3D>(std::move(result).getValue());
    engine.getService<haylen::navigation3d::Navigation3DPlugin>().track(mesh);
    promise.resolveWith([mesh](lua_State* state) { lua::Userdata::emplace<haylen::navigation3d::NavMesh3D>(state, mesh); });
}

int NavMesh3DBinding::decode(lua_State* L) {
    std::size_t size = 0;
    const char* bytes = luaL_checklstring(L, 1, &size);
    const std::string name = lua_isnoneornil(L, 2) ? std::string("bytes") : lua::Stack::read<std::string>(L, 2);
    const std::span<const std::uint8_t> view(reinterpret_cast<const std::uint8_t*>(bytes), size);
    const std::shared_ptr<haylen::navigation3d::Backend3D> backend = getBackend(L);
    push(L, std::make_shared<haylen::navigation3d::NavMesh3D>(haylen::navigation3d::NavMesh3D::decode(*backend, view, name)));
    return 1;
}

// Snaps a point to the mesh with `findNearest(point[, options])` and returns `{position, polygon, area}`, or `nil`.
int NavMesh3DBinding::findNearest(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 3);
    NavigationOptions3D::pushLocation(L, self, self.findNearest(lua::Stack::read<haylen::math::Vec3>(L, 2), options));
    return 1;
}

// Finds a path with `findPath(start, goal[, options])` and returns `{points, links, status, length}`.
int NavMesh3DBinding::findPath(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 4);
    const haylen::navigation3d::NavMesh3D::Path path = self.findPath(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), options);
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, path.points);
    lua_setfield(L, -2, "points");
    lua_createtable(L, static_cast<int>(path.links.size()), 0);
    for (std::size_t index = 0; index < path.links.size(); ++index) {
        lua_pushinteger(L, static_cast<lua_Integer>(path.links[index]));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
    lua_setfield(L, -2, "links");
    lua::Stack::push(L, path.status);
    lua_setfield(L, -2, "status");
    lua::Stack::push(L, path.length);
    lua_setfield(L, -2, "length");
    return 1;
}

// Casts a ray along the surface with `raycast(start, end[, options])` and returns `{point, normal, distance, fraction, polygon}`, or `nil` when the ray reaches its end.
int NavMesh3DBinding::raycast(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 4);
    const std::optional<haylen::navigation3d::NavRayHit3D> hit = self.raycast(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), options);
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua::math::Geometry3DBinding::pushHit(L, hit->hit);
    lua_pushinteger(L, static_cast<lua_Integer>(hit->polygon));
    lua_setfield(L, -2, "polygon");
    return 1;
}

int NavMesh3DBinding::moveAlongSurface(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 4);
    NavigationOptions3D::pushLocation(L, self, self.moveAlongSurface(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), options));
    return 1;
}

// Finds the closest wall with `findDistanceToWall(point, radius[, options])` and returns `{distance, position, normal}`, or `nil` when no wall is within the radius.
int NavMesh3DBinding::findDistanceToWall(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 4);
    const std::optional<haylen::navigation3d::NavMesh3D::WallHit> wall = self.findDistanceToWall(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<float>(L, 3), options);
    if (!wall) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 3);
    lua::Stack::push(L, wall->distance);
    lua_setfield(L, -2, "distance");
    lua::Stack::push(L, wall->position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, wall->normal);
    lua_setfield(L, -2, "normal");
    return 1;
}

int NavMesh3DBinding::findRandomPoint(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 2, {NavigationOptions3D::kRandomFields});
    haylen::math::Random own;
    haylen::math::Random& random = NavigationOptions3D::readRandom(L, 2, own);
    NavigationOptions3D::pushLocation(L, self, self.findRandomPoint(random, options));
    return 1;
}

int NavMesh3DBinding::findRandomPointAround(lua_State* L) {
    const haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::NavMesh3D::QueryOptions options = NavigationOptions3D::readQuery(L, 4, {NavigationOptions3D::kRandomFields});
    haylen::math::Random own;
    haylen::math::Random& random = NavigationOptions3D::readRandom(L, 4, own);
    NavigationOptions3D::pushLocation(L, self, self.findRandomPointAround(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<float>(L, 3), random, options));
    return 1;
}

int NavMesh3DBinding::newFilter(lua_State* L) {
    NavQueryFilter3DBinding::create(L, check(L), 2);
    return 1;
}

// Returns the number of an area with `area(name)`.
int NavMesh3DBinding::area(lua_State* L) {
    lua_pushinteger(L, check(L).getArea(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int NavMesh3DBinding::addObstacle(lua_State* L) {
    lua_pushinteger(L, check(L).addObstacle(NavigationOptions3D::readObstacle(L, 2)));
    return 1;
}

int NavMesh3DBinding::setObstacle(lua_State* L) {
    check(L).setObstacle(lua::Stack::read<std::uint32_t>(L, 2), NavigationOptions3D::readObstacle(L, 3));
    return 0;
}

int NavMesh3DBinding::removeObstacle(lua_State* L) {
    lua::Stack::push(L, check(L).removeObstacle(lua::Stack::read<std::uint32_t>(L, 2)));
    return 1;
}

int NavMesh3DBinding::obstacle(lua_State* L) {
    const std::optional<haylen::navigation3d::NavObstacle3D> found = check(L).getObstacle(lua::Stack::read<std::uint32_t>(L, 2));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    NavigationOptions3D::pushObstacle(L, *found);
    return 1;
}

int NavMesh3DBinding::addLink(lua_State* L) {
    lua_pushinteger(L, check(L).addLink(NavigationOptions3D::readLink(L, 2, 3, 4)));
    return 1;
}

int NavMesh3DBinding::removeLink(lua_State* L) {
    lua::Stack::push(L, check(L).removeLink(lua::Stack::read<std::uint32_t>(L, 2)));
    return 1;
}

int NavMesh3DBinding::link(lua_State* L) {
    const std::optional<haylen::navigation3d::NavLink3D> found = check(L).getLink(lua::Stack::read<std::uint32_t>(L, 2));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    NavigationOptions3D::pushLink(L, *found);
    return 1;
}

// Bakes the tiles that touch a box again with `rebuildAsync(geometry, box[, {owner, cancel}])`, from a copy of the geometry, and returns a promise that resolves once every tile is in place.
int NavMesh3DBinding::rebuildAsync(lua_State* L) {
    haylen::navigation3d::NavMesh3D& self = check(L);
    const haylen::navigation3d::SourceGeometry3D& geometry = lua::Userdata::check<haylen::navigation3d::SourceGeometry3D>(L, 2);
    const auto box = lua::Stack::read<haylen::math::Box3D>(L, 3);
    lua::Promise::checkOptions(L, 4);
    self.rebuild(std::make_shared<const haylen::navigation3d::SourceGeometry3D>(geometry), box);
    return pushUpdated(L, 4, "mesh:rebuildAsync");
}

// Returns a promise with `updatedAsync([{owner, cancel}])` that resolves once no tile waits for its rebuild, or rejects with the error of a rebuild that failed.
int NavMesh3DBinding::updatedAsync(lua_State* L) {
    static_cast<void>(check(L));
    lua::Promise::checkOptions(L, 2);
    return pushUpdated(L, 2, "mesh:updatedAsync");
}

// An owner or a cancellation that gives the promise up leaves the tiles rebuilding, since other promises and the mesh itself wait for them. The plugin holds the mesh until its tiles are in place, so the promise settles also when the app let go of the mesh.
int NavMesh3DBinding::pushUpdated(lua_State* L, int options, std::string_view function) {
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const std::shared_ptr<haylen::navigation3d::NavMesh3D>& mesh = lua::Userdata::checkShared<haylen::navigation3d::NavMesh3D>(L, 1);
    const lua::Promise promise(engine);
    promise.tie(L, options, function);
    mesh->whenUpToDate([promise](haylen::core::Result<void> result) { promise.settle(std::move(result)); });
    engine.getService<haylen::navigation3d::Navigation3DPlugin>().keepUntilUpToDate(mesh);
    promise.push(L);
    return 1;
}

int NavMesh3DBinding::encode(lua_State* L) {
    const std::vector<std::uint8_t> bytes = check(L).encode();
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

// Writes the corners of the triangles of the surface into a new float buffer, nine numbers for each triangle, such as to draw the mesh.
int NavMesh3DBinding::triangles(lua_State* L) {
    const haylen::navigation3d::NavMesh3D::Triangles all = check(L).getTriangles();
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(all.corners.size() * 3);
    const std::span<float> values = buffer->getValues();
    for (std::size_t corner = 0; corner < all.corners.size(); ++corner) {
        values[corner * 3] = all.corners[corner].x;
        values[corner * 3 + 1] = all.corners[corner].y;
        values[corner * 3 + 2] = all.corners[corner].z;
    }
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int NavMesh3DBinding::tileCount(lua_State* L) {
    lua::Stack::push(L, check(L).getTileCount());
    return 1;
}

int NavMesh3DBinding::polygonCount(lua_State* L) {
    lua::Stack::push(L, check(L).getPolygonCount());
    return 1;
}

int NavMesh3DBinding::obstacleCount(lua_State* L) {
    lua::Stack::push(L, check(L).getObstacleCount());
    return 1;
}

int NavMesh3DBinding::linkCount(lua_State* L) {
    lua::Stack::push(L, check(L).getLinkCount());
    return 1;
}

int NavMesh3DBinding::areas(lua_State* L) {
    lua::Stack::push(L, check(L).getAreas());
    return 1;
}

int NavMesh3DBinding::bounds(lua_State* L) {
    lua::Stack::push(L, check(L).getBounds());
    return 1;
}

int NavMesh3DBinding::settings(lua_State* L) {
    NavigationOptions3D::pushSettings(L, check(L).getSettings());
    return 1;
}

int NavMesh3DBinding::capabilities(lua_State* L) {
    pushCapabilities(L, check(L).getCapabilities());
    return 1;
}

// Returns what a backend offers besides the nearest point and the paths with `capabilities([backend])`, of the selected backend without a name.
int NavMesh3DBinding::backendCapabilities(lua_State* L) {
    const std::shared_ptr<haylen::navigation3d::Backend3D> backend = lua_isnoneornil(L, 1) ? getBackend(L) : lua::Runtime::getEngine(L).getService<haylen::navigation3d::Navigation3DPlugin>().getBackends().get(luaL_checkstring(L, 1));
    pushCapabilities(L, backend->getCapabilities());
    return 1;
}

void NavMesh3DBinding::pushCapabilities(lua_State* L, const haylen::navigation3d::NavigationCapabilities3D& capabilities) {
    const std::array<std::pair<const char*, bool>, 9> fields{{{"files", capabilities.files}, {"walls", capabilities.walls}, {"randomPoints", capabilities.randomPoints}, {"obstacles", capabilities.obstacles}, {"links", capabilities.links}, {"rebuilds", capabilities.rebuilds}, {"triangles", capabilities.triangles}, {"crowds", capabilities.crowds}, {"debugDrawing", capabilities.debugDrawing}}};
    lua_createtable(L, 0, static_cast<int>(fields.size()));
    for (const auto& [name, named] : fields) {
        lua_pushboolean(L, named ? 1 : 0);
        lua_setfield(L, -2, name);
    }
}

int NavMesh3DBinding::upToDate(lua_State* L) {
    lua::Stack::push(L, check(L).isUpToDate());
    return 1;
}

int NavMesh3DBinding::pendingTiles(lua_State* L) {
    lua::Stack::push(L, check(L).getPendingTileCount());
    return 1;
}

void NavMesh3DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::navigation3d::NavMesh3D>(L).function("findNearest", &lua::Binding::native<&findNearest>).function("findPath", &lua::Binding::native<&findPath>).function("raycast", &lua::Binding::native<&raycast>).function("moveAlongSurface", &lua::Binding::native<&moveAlongSurface>).function("findDistanceToWall", &lua::Binding::native<&findDistanceToWall>).function("findRandomPoint", &lua::Binding::native<&findRandomPoint>).function("findRandomPointAround", &lua::Binding::native<&findRandomPointAround>).function("newFilter", &lua::Binding::native<&newFilter>).function("area", &lua::Binding::native<&area>).function("addObstacle", &lua::Binding::native<&addObstacle>).function("setObstacle", &lua::Binding::native<&setObstacle>).function("removeObstacle", &lua::Binding::native<&removeObstacle>).function("obstacle", &lua::Binding::native<&obstacle>).function("addLink", &lua::Binding::native<&addLink>).function("removeLink", &lua::Binding::native<&removeLink>).function("link", &lua::Binding::native<&link>).function("rebuildAsync", &lua::Binding::native<&rebuildAsync>).function("updatedAsync", &lua::Binding::native<&updatedAsync>).function("encode", &lua::Binding::native<&encode>).function("triangles", &lua::Binding::native<&triangles>).property("tileCount", &lua::Binding::native<&tileCount>).property("polygonCount", &lua::Binding::native<&polygonCount>).property("obstacleCount", &lua::Binding::native<&obstacleCount>).property("linkCount", &lua::Binding::native<&linkCount>).property("areas", &lua::Binding::native<&areas>).property("bounds", &lua::Binding::native<&bounds>).property("settings", &lua::Binding::native<&settings>).property("capabilities", &lua::Binding::native<&capabilities>).property("upToDate", &lua::Binding::native<&upToDate>).property("pendingTiles", &lua::Binding::native<&pendingTiles>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::navigation3d::NavMesh3D>>).install();
    lua::RegisteredObjects::add<haylen::navigation3d::NavMesh3D>(L);
}

} // namespace haylen::lua::navigation3d
