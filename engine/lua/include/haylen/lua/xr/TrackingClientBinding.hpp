// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `47c66c9cce6aab5d05e4a349dbd943a6cfafe295c9196d0f3a97bfa5786094e9`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::lua::xr {

// The client of the interface `haylen.xr.Tracking` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. Where a runtime or an extension publishes what it tracks of a session of XR: the hands of the person and the planes, the meshes and the anchors of the world around them, in the space of the session at the moment that the frame of `beginFrame` shows. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`.
class TrackingClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Tracking";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 9> methods{{
            {"setHand", &setHand},
            {"removeHand", &removeHand},
            {"setPlane", &setPlane},
            {"removePlane", &removePlane},
            {"setMesh", &setMesh},
            {"removeMesh", &removeMesh},
            {"setAnchor", &setAnchor},
            {"removeAnchor", &removeAnchor},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int setHand(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto hand = readXrTrackingHand(L, 2);
            const auto joints = readXrTrackingJointList(L, 3, storage);
            client.setHand(hand, joints);
            return 0;
        });
        // clang-format on
    }

    static int removeHand(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, 2);
            client.removeHand(handedness);
            return 0;
        });
        // clang-format on
    }

    static int setPlane(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto plane = readXrTrackingPlane(L, 2, storage);
            const auto polygon = readVec2List(L, 3, storage);
            client.setPlane(plane, polygon);
            return 0;
        });
        // clang-format on
    }

    static int removePlane(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removePlane(id);
            return 0;
        });
        // clang-format on
    }

    static int setMesh(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto mesh = readXrTrackingSceneMesh(L, 2, storage);
            const auto vertices = readVec3List(L, 3, storage);
            const auto indices = readU32List(L, 4, storage);
            client.setMesh(mesh, vertices, indices);
            return 0;
        });
        // clang-format on
    }

    static int removeMesh(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeMesh(id);
            return 0;
        });
        // clang-format on
    }

    static int setAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto anchor = readXrTrackingAnchor(L, 2, storage);
            client.setAnchor(anchor);
            return 0;
        });
        // clang-format on
    }

    static int removeAnchor(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::TrackingClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto id = haylen::lua::Stack::read<std::uint64_t>(L, 2);
            client.removeAnchor(id);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static std::span<const uint32_t> readU32List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<uint32_t> items = storage.makeItems<uint32_t>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::lua::Stack::read<std::uint32_t>(L, -1);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenVec2> readVec2List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec2> items = storage.makeItems<HaylenVec2>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec2>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static std::span<const HaylenVec3> readVec3List(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenVec3> items = storage.makeItems<HaylenVec3>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(haylen::lua::Stack::read<haylen::math::Vec3>(L, -1));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Location readXrSessionLocation(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Location result;
        lua_getfield(L, table, "tracked");
        if (!lua_isnil(L, -1)) {
            result.tracked = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::SessionClient::Pose readXrSessionPose(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::SessionClient::Pose result;
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec3>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "orientation");
        if (!lua_isnil(L, -1)) {
            result.orientation = haylen::lua::Stack::read<haylen::math::Quat>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Anchor readXrTrackingAnchor(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Anchor result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "persistentId");
        if (!lua_isnil(L, -1)) {
            result.persistentId = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Hand readXrTrackingHand(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Hand result;
        lua_getfield(L, table, "handedness");
        if (!lua_isnil(L, -1)) {
            result.handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pinch");
        if (!lua_isnil(L, -1)) {
            result.pinch = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "aim");
        if (!lua_isnil(L, -1)) {
            result.aim = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Joint readXrTrackingJoint(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Joint result;
        lua_getfield(L, table, "location");
        if (!lua_isnil(L, -1)) {
            result.location = readXrSessionLocation(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "radius");
        if (!lua_isnil(L, -1)) {
            result.radius = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenXrTrackingJoint> readXrTrackingJointList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenXrTrackingJoint> items = storage.makeItems<HaylenXrTrackingJoint>(count);
        const std::span<haylen::xr::TrackingClient::Joint> values = storage.makeItems<haylen::xr::TrackingClient::Joint>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            values[position] = readXrTrackingJoint(L, -1);
            items[position] = haylen::xr::TrackingClient::Joint::toC(values[position]);
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::Plane readXrTrackingPlane(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::Plane result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "alignment");
        if (!lua_isnil(L, -1)) {
            result.alignment = haylen::lua::Stack::read<haylen::xr::TrackingClient::PlaneAlignment>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient::SceneMesh readXrTrackingSceneMesh(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::TrackingClient::SceneMesh result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "pose");
        if (!lua_isnil(L, -1)) {
            result.pose = readXrSessionPose(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "label");
        if (!lua_isnil(L, -1)) {
            result.label = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::xr
