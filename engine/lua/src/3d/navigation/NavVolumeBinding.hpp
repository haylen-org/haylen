#pragma once

#include <cstdint>
#include <optional>
#include <utility>

#include "haylen/3d/navigation/NavVolume3D.hpp"
#include "haylen/3d/navigation/VolumeSearch3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua::navigation3d {

// A navigation volume held by Lua, with the search that its queries on the frame thread reuse, so a repeated search allocates only its answer.
struct VolumeHandle {
    explicit VolumeHandle(haylen::navigation3d::NavVolume3D value) noexcept : volume(std::move(value)) {}

    haylen::navigation3d::NavVolume3D volume;
    haylen::navigation3d::VolumeSearch3D search;
};

} // namespace haylen::lua::navigation3d

namespace haylen::lua {

template <> struct Type<lua::navigation3d::VolumeHandle> {
    static constexpr const char* kName = "haylen.NavVolume3D";
    using Storage = lua::navigation3d::VolumeHandle;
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
    [[nodiscard]] static VolumeHandle& check(lua_State* L);
    static void settleBuild(const lua::Promise& promise, haylen::core::JobSystem::Result<haylen::navigation3d::NavVolume3D> result);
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
