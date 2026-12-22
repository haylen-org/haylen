// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d06ce48fc16bb14f55a63ac6ad902faae01501c50425a1c116cb347c4d0e62a2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/SocketsClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.Sockets` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The TCP client of a platform whose apps open no connection of their own on the event loop of the engine, such as a console, which the sockets of the engine connect through instead. A port or a plugin provides it.
class SocketsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.Sockets";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 2> methods{{
            {"connect", &connect},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int connect(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::SocketsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto host = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto port = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto options = readPlatformSocketsOptions(L, 4);
            const auto events = haylen::lua::ContractValues::readCallback(L, 5, &pushCPlatformSocketsEvent);
            const auto result = client.connect(host, port, options, events);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.platform.SocketConnection");
            return 1;
        });
        // clang-format on
    }

    static void pushCPlatformSocketsEvent(lua_State* L, const void* value) {
        pushPlatformSocketsEvent(L, haylen::platform::SocketsClient::Event::fromC(*static_cast<const HaylenPlatformSocketsEvent*>(value)));
    }

    static void pushPlatformSocketsEvent(lua_State* L, const haylen::platform::SocketsClient::Event& value) {
        lua_createtable(L, 0, 3);
        haylen::lua::Stack::push(L, value.kind);
        lua_setfield(L, -2, "kind");
        haylen::lua::ContractValues::pushBytes(L, value.data);
        lua_setfield(L, -2, "data");
        haylen::lua::Stack::push(L, value.text);
        lua_setfield(L, -2, "text");
    }

    [[nodiscard]] static haylen::platform::SocketsClient::Options readPlatformSocketsOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::platform::SocketsClient::Options result;
        lua_getfield(L, table, "security");
        if (!lua_isnil(L, -1)) {
            result.security = haylen::lua::Stack::read<haylen::platform::SocketsClient::Security>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "connectTimeout");
        if (!lua_isnil(L, -1)) {
            result.connectTimeout = haylen::lua::Stack::read<float>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "noDelay");
        if (!lua_isnil(L, -1)) {
            result.noDelay = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::platform
