// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `5d873e8ddc172b9bd2db6b1390dfb90313395cd4a71fd3cfbd3ca31892f9db35`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::lua::xr {

// The client of the interface `haylen.xr.Runtime` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A runtime of XR, which a plugin adds to `Runtimes`: it tells whether it runs a mode of session and opens the sessions of that mode. The engine asks the runtimes in the order they were added, the last one first, so a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine.
class RuntimeClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.xr.Runtime";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"getName", &getName},
            {"getSupport", &getSupport},
            {"open", &open},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int getName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::RuntimeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto result = client.getName();
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getSupport(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::RuntimeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto mode = haylen::lua::Stack::read<haylen::xr::RuntimeClient::Mode>(L, 2);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCXrRuntimeSupport);
            client.getSupport(mode, done);
            return 0;
        });
        // clang-format on
    }

    static int open(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::xr::RuntimeClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto request = readXrRuntimeRequest(L, 2, storage);
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCXrSessionEvent);
            const auto result = client.open(request, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.xr.Session");
            return 1;
        });
        // clang-format on
    }

    static void pushCXrRuntimeSupport(lua_State* L, const void* value) {
        pushXrRuntimeSupport(L, haylen::xr::RuntimeClient::Support::fromC(*static_cast<const HaylenXrRuntimeSupport*>(value)));
    }

    static void pushCXrSessionEvent(lua_State* L, const void* value) {
        pushXrSessionEvent(L, haylen::xr::SessionClient::Event::fromC(*static_cast<const HaylenXrSessionEvent*>(value)));
    }

    static void pushXrRuntimeSupport(lua_State* L, const haylen::xr::RuntimeClient::Support& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.reason);
        lua_setfield(L, -2, "reason");
    }

    static void pushXrSessionEvent(lua_State* L, const haylen::xr::SessionClient::Event& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::Stack::push(L, value.state);
        lua_setfield(L, -2, "state");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)));
            lua_pop(L, 1);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::RuntimeClient::Request readXrRuntimeRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::RuntimeClient::Request result;
        lua_getfield(L, table, "mode");
        if (!lua_isnil(L, -1)) {
            result.mode = haylen::lua::Stack::read<haylen::xr::RuntimeClient::Mode>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "space");
        if (!lua_isnil(L, -1)) {
            result.space = haylen::lua::Stack::read<haylen::xr::SessionClient::Space>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "required");
        if (!lua_isnil(L, -1)) {
            result.required = readStringList(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "optional");
        if (!lua_isnil(L, -1)) {
            result.optional = readStringList(L, -1, storage);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::xr
