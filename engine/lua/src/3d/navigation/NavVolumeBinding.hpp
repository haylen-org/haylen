#pragma once

#include <cstdint>
#include <optional>

#include "3d/navigation/ScriptedNavVolume3D.hpp"
#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

template <> struct Type<lua::navigation3d::ScriptedNavVolume3D> {
    static constexpr const char* kName = "haylen.NavVolume3D";
    using Storage = lua::navigation3d::ScriptedNavVolume3D;
};

} // namespace haylen::lua

namespace haylen::lua::navigation3d {

// Installs the `NavVolume3D` class: the paths, nearest points and rays of the open space of a navigation volume, its filters and its cells.
class NavVolumeBinding final {
  public:
    static void install(lua_State* L);

    // Bakes with `buildVolume(geometry[, settings])` and `buildVolumeAsync(geometry[, settings])`.
    static int build(lua_State* L);
    static int buildAsync(lua_State* L);

  private:
    [[nodiscard]] static ScriptedNavVolume3D& check(lua_State* L);
    static void settleBuild(haylen::core::Engine& engine, const lua::Promise& promise, haylen::core::JobSystem::Result<haylen::navigation3d::NavVolume3D> result);
    static void settlePath(const lua::Promise& promise, haylen::core::JobSystem::Result<std::optional<haylen::navigation3d::NavVolume3D::Path>> result);
    static void pushPath(lua_State* L, const haylen::navigation3d::NavVolume3D::Path& path);
    static void pushArea(lua_State* L, const haylen::navigation3d::NavVolume3D& volume, std::uint8_t area);

    static int findPath(lua_State* L);
    static int findPathAsync(lua_State* L);
    static int findNearest(lua_State* L);
    static int raycast(lua_State* L);
    static int newFilter(lua_State* L);
    static int area(lua_State* L);
    static int cells(lua_State* L);
    static int cellCount(lua_State* L);
    static int areas(lua_State* L);
    static int bounds(lua_State* L);
    static int settings(lua_State* L);
};

} // namespace haylen::lua::navigation3d
