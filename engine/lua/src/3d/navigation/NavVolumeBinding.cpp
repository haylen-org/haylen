#include "3d/navigation/NavVolumeBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/navigation/GeometryBinding.hpp"
#include "3d/navigation/NavigationOptions.hpp"
#include "3d/navigation/QueryFilterBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::navigation3d {

ScriptedNavVolume3D& NavVolumeBinding::check(lua_State* L) {
    return lua::Userdata::check<ScriptedNavVolume3D>(L, 1);
}

int NavVolumeBinding::build(lua_State* L) {
    const haylen::navigation3d::SourceGeometry& geometry = lua::Userdata::check<haylen::navigation3d::SourceGeometry>(L, 1);
    const haylen::navigation3d::NavVolume3D::Settings settings = NavigationOptions::readVolumeSettings(L, 2);
    auto volume = std::make_shared<const haylen::navigation3d::NavVolume3D>(haylen::navigation3d::NavVolume3D::build(geometry, settings));
    lua::Runtime::getEngine(L).getService<haylen::navigation3d::Navigation3DPlugin>().track(volume);
    lua::Userdata::emplace<ScriptedNavVolume3D>(L, std::move(volume));
    return 1;
}

// The bake reads a copy of the geometry, so the app may change its geometry while the bake runs.
int NavVolumeBinding::buildAsync(lua_State* L) {
    const haylen::navigation3d::SourceGeometry& geometry = lua::Userdata::check<haylen::navigation3d::SourceGeometry>(L, 1);
    const haylen::navigation3d::NavVolume3D::Settings settings = NavigationOptions::readVolumeSettings(L, 2, lua::Promise::kTieOptions);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);

    // clang-format off
    haylen::navigation3d::NavVolume3D::buildAsync(engine.getJobs(), std::make_shared<const haylen::navigation3d::SourceGeometry>(geometry), settings, [&engine, promise](haylen::core::JobSystem::Result<haylen::navigation3d::NavVolume3D> result) {
        settleBuild(engine, promise, std::move(result));
    });
    // clang-format on
    promise.tie(L, 2, "navigation3d.buildVolumeAsync");
    promise.push(L);
    return 1;
}

// Every coroutine that awaits the bake receives the same volume.
void NavVolumeBinding::settleBuild(haylen::core::Engine& engine, const lua::Promise& promise, haylen::core::JobSystem::Result<haylen::navigation3d::NavVolume3D> result) {
    if (!result.isOk()) {
        promise.reject(std::move(result.error));
        return;
    }

    auto volume = std::make_shared<const haylen::navigation3d::NavVolume3D>(std::move(*result.value));
    engine.getService<haylen::navigation3d::Navigation3DPlugin>().track(volume);
    promise.resolveWith([volume](lua_State* state) { lua::Userdata::emplace<ScriptedNavVolume3D>(state, volume); });
}

void NavVolumeBinding::settlePath(const lua::Promise& promise, haylen::core::JobSystem::Result<std::optional<haylen::navigation3d::NavVolume3D::Path>> result) {
    // clang-format off
    promise.settle(std::move(result), [](lua_State* state, const std::optional<haylen::navigation3d::NavVolume3D::Path>& path) {
        if (!path) {
            lua_pushnil(state);
            return;
        }

        pushPath(state, *path);
    });
    // clang-format on
}

void NavVolumeBinding::pushPath(lua_State* L, const haylen::navigation3d::NavVolume3D::Path& path) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, path.points);
    lua_setfield(L, -2, "points");
    lua::Stack::push(L, path.partial);
    lua_setfield(L, -2, "partial");
    lua::Stack::push(L, path.length);
    lua_setfield(L, -2, "length");
}

void NavVolumeBinding::pushArea(lua_State* L, const haylen::navigation3d::NavVolume3D& volume, std::uint8_t area) {
    lua::Stack::push(L, std::string_view(volume.getAreas()[area - 1U]));
}

// Finds a path with `findPath(start, goal[, options])` and returns `{points, partial, length}`, or `nil` when the start or the goal is not near open space.
int NavVolumeBinding::findPath(lua_State* L) {
    ScriptedNavVolume3D& self = check(L);
    const haylen::navigation3d::NavVolume3D::QueryOptions options = NavigationOptions::readVolumeQuery(L, 4);
    haylen::navigation3d::NavVolume3D::Path path;
    if (!self.search.findPath(*self.volume, lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), path, options)) {
        lua_pushnil(L);
        return 1;
    }

    pushPath(L, path);
    return 1;
}

// Searches on the task pool with `findPathAsync(start, goal[, options])`, whose options also take `owner` and `cancel`, and returns a promise of what `findPath` returns.
int NavVolumeBinding::findPathAsync(lua_State* L) {
    const ScriptedNavVolume3D& self = check(L);
    const haylen::navigation3d::NavVolume3D::QueryOptions options = NavigationOptions::readVolumeQuery(L, 4, {lua::Promise::kTieOptions});
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);

    // clang-format off
    self.volume->findPathAsync(engine.getJobs(), lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), options, [promise](haylen::core::JobSystem::Result<std::optional<haylen::navigation3d::NavVolume3D::Path>> result) {
        settlePath(promise, std::move(result));
    });
    // clang-format on
    promise.tie(L, 4, "volume:findPathAsync");
    promise.push(L);
    return 1;
}

// Snaps a point to open space with `findNearest(point[, options])` and returns `{position, area}`, or `nil`.
int NavVolumeBinding::findNearest(lua_State* L) {
    const ScriptedNavVolume3D& self = check(L);
    const haylen::navigation3d::NavVolume3D::QueryOptions options = NavigationOptions::readVolumeQuery(L, 3);
    const std::optional<haylen::navigation3d::NavVolume3D::Location> found = self.volume->findNearest(lua::Stack::read<haylen::math::Vec3>(L, 2), options);
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, found->position);
    lua_setfield(L, -2, "position");
    pushArea(L, *self.volume, found->area);
    lua_setfield(L, -2, "area");
    return 1;
}

// Casts a line with `raycast(start, end[, options])` and returns `{hit, fraction, position, normal}`, or `nil` when the start is not in open space.
int NavVolumeBinding::raycast(lua_State* L) {
    const ScriptedNavVolume3D& self = check(L);
    const haylen::navigation3d::NavVolume3D::QueryOptions options = NavigationOptions::readVolumeQuery(L, 4);
    const std::optional<haylen::navigation3d::NavVolume3D::RayHit> hit = self.volume->raycast(lua::Stack::read<haylen::math::Vec3>(L, 2), lua::Stack::read<haylen::math::Vec3>(L, 3), options);
    if (!hit) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, hit->hit);
    lua_setfield(L, -2, "hit");
    lua::Stack::push(L, hit->fraction);
    lua_setfield(L, -2, "fraction");
    lua::Stack::push(L, hit->position);
    lua_setfield(L, -2, "position");
    if (hit->hit) {
        lua::Stack::push(L, hit->normal);
        lua_setfield(L, -2, "normal");
    }
    return 1;
}

int NavVolumeBinding::newFilter(lua_State* L) {
    QueryFilterBinding::create(L, *check(L).volume, 2);
    return 1;
}

// Returns the number of an area with `area(name)`.
int NavVolumeBinding::area(lua_State* L) {
    lua_pushinteger(L, check(L).volume->getArea(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

// Writes every open cell into a new float buffer, seven numbers for each cell: the smallest corner, the largest corner and the number of its area, such as to draw the volume.
int NavVolumeBinding::cells(lua_State* L) {
    const std::vector<haylen::navigation3d::NavVolume3D::Cell> all = check(L).volume->getCells();
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(all.size() * 7);
    const std::span<float> values = buffer->getValues();
    for (std::size_t cell = 0; cell < all.size(); ++cell) {
        const haylen::navigation3d::NavVolume3D::Cell& item = all[cell];
        const std::array<float, 7> numbers{item.box.min.x, item.box.min.y, item.box.min.z, item.box.max.x, item.box.max.y, item.box.max.z, static_cast<float>(item.area)};
        std::ranges::copy(numbers, values.begin() + static_cast<std::ptrdiff_t>(cell * 7));
    }
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int NavVolumeBinding::cellCount(lua_State* L) {
    lua::Stack::push(L, check(L).volume->getCellCount());
    return 1;
}

int NavVolumeBinding::areas(lua_State* L) {
    lua::Stack::push(L, check(L).volume->getAreas());
    return 1;
}

int NavVolumeBinding::bounds(lua_State* L) {
    lua::Stack::push(L, check(L).volume->getBounds());
    return 1;
}

int NavVolumeBinding::settings(lua_State* L) {
    NavigationOptions::pushVolumeSettings(L, check(L).volume->getSettings());
    return 1;
}

void NavVolumeBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedNavVolume3D>(L).function("findPath", &lua::Binding::native<&findPath>).function("findPathAsync", &lua::Binding::native<&findPathAsync>).function("findNearest", &lua::Binding::native<&findNearest>).function("raycast", &lua::Binding::native<&raycast>).function("newFilter", &lua::Binding::native<&newFilter>).function("area", &lua::Binding::native<&area>).function("cells", &lua::Binding::native<&cells>).property("cellCount", &lua::Binding::native<&cellCount>).property("areas", &lua::Binding::native<&areas>).property("bounds", &lua::Binding::native<&bounds>).property("settings", &lua::Binding::native<&settings>).install();
}

} // namespace haylen::lua::navigation3d
