// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `74307d3d296adced74a259ffc08de0392c6d8aaf6eeb5caffd4e0ec10ea01536`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::lua::platform {

// The client of the interface `haylen.platform.NativeViewMaker` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The maker of one native view of a plugin, which a plugin adds to `haylen.platform.NativeViewMakers` and which makes the content of every node that names its plugin and its view.
class NativeViewMakerClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.NativeViewMaker";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"make", &make},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int make(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::NativeViewMakerClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readPlatformNativeViewMakerRequest(L, 2, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCPlatformNativeViewsEvent);
            const auto result = client.make(request, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.NativeViewContent");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformNativeViewsEvent(lua_State* L, const void* value) {
        pushPlatformNativeViewsEvent(L, haylen::platform::NativeViewsClient::Event::fromC(*static_cast<const HaylenPlatformNativeViewsEvent*>(value)));
    }

    static void pushPlatformNativeViewsEvent(lua_State* L, const haylen::platform::NativeViewsClient::Event& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.size);
        lua_setfield(L, -2, "size");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::Stack::push(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }

    [[nodiscard]] static haylen::platform::NativeViewMakerClient::Request readPlatformNativeViewMakerRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::NativeViewMakerClient::Request result;
        lua_getfield(L, table, "id");
        if (!lua_isnil(L, -1)) {
            result.id = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "params");
        if (!lua_isnil(L, -1)) {
            result.params = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "mode");
        if (!lua_isnil(L, -1)) {
            result.mode = haylen::lua::Stack::read<haylen::platform::NativeViewsClient::Mode>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "interaction");
        if (!lua_isnil(L, -1)) {
            result.interaction = haylen::lua::Stack::read<haylen::platform::NativeViewsClient::Interaction>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "focusable");
        if (!lua_isnil(L, -1)) {
            result.focusable = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "parent");
        if (!lua_isnil(L, -1)) {
            result.parent = haylen::lua::Stack::read<std::uint64_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
