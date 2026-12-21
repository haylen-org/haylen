// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `b2e9ddf6badd78b571c36d0ba8df6ceefb50a9dce802da0f4768d41dea3b97e0`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/DisplaysClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Displays` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. The displays of a plugin last for the whole process until the plugin removes them.
class DisplaysClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Displays";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 6> methods{{
            {"add", &add},
            {"update", &update},
            {"setPresence", &setPresence},
            {"postInput", &postInput},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto description = readPlatformDisplaysDescription(L, 2, storage);
            client.add(description);
            return 0;
        });
        // clang-format on
    }

    static int update(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto description = readPlatformDisplaysDescription(L, 2, storage);
            client.update(description);
            return 0;
        });
        // clang-format on
    }

    static int setPresence(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto presence = haylen::lua::Stack::read<haylen::platform::DisplaysClient::Presence>(L, 3);
            client.setPresence(id, presence);
            return 0;
        });
        // clang-format on
    }

    static int postInput(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto input = readPlatformDisplaysInput(L, 3, storage);
            client.postInput(id, input);
            return 0;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::DisplaysClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            client.remove(id);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::DisplaysClient::Description readPlatformDisplaysDescription(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DisplaysClient::Description result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "plugin");
        if (!lua_isnil(L, -1)) {
            result.plugin = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "bounds");
        if (!lua_isnil(L, -1)) {
            result.bounds = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "workArea");
        if (!lua_isnil(L, -1)) {
            result.workArea = haylen::lua::Stack::read<haylen::math::Rect2D>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scale");
        if (!lua_isnil(L, -1)) {
            result.scale = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "refreshRate");
        if (!lua_isnil(L, -1)) {
            result.refreshRate = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "headroom");
        if (!lua_isnil(L, -1)) {
            result.headroom = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "appearance");
        if (!lua_isnil(L, -1)) {
            result.appearance = haylen::lua::Stack::read<haylen::platform::DisplaysClient::Appearance>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "surfaceKind");
        if (!lua_isnil(L, -1)) {
            result.surfaceKind = haylen::lua::Stack::read<haylen::platform::DisplaysClient::SurfaceKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "surface");
        if (!lua_isnil(L, -1)) {
            result.surface = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::platform::DisplaysClient::Input readPlatformDisplaysInput(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::DisplaysClient::Input result;
        lua_getfield(L, table, "kind");
        if (!lua_isnil(L, -1)) {
            result.kind = haylen::lua::Stack::read<haylen::platform::DisplaysClient::InputKind>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "position");
        if (!lua_isnil(L, -1)) {
            result.position = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "scroll");
        if (!lua_isnil(L, -1)) {
            result.scroll = haylen::lua::Stack::read<haylen::math::Vec2>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "precise");
        if (!lua_isnil(L, -1)) {
            result.precise = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "phase");
        if (!lua_isnil(L, -1)) {
            result.phase = haylen::lua::Stack::read<haylen::platform::DisplaysClient::ScrollPhase>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "key");
        if (!lua_isnil(L, -1)) {
            result.key = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
