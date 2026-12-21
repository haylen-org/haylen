// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e7a8a984e70d9a1a38a8dca4eeddc8d3c3a0434eef0ecba1554f80f0e0732fa2`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/EventsClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::core {

// The client of the service `haylen.core.Events` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The event bus of the engine: plugins hear the events of the engine, of other plugins and of the app by the ids of their types, with owners and priorities, and publish the events of their own types. One listener that fails keeps no other from hearing the event.
class EventsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.core.Events";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"listen", &listen},
            {"emit", &emit},
            {"consume", &consume},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int listen(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EventsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto type = haylen::lua::Stack::read<std::uint32_t>(L, 2);
            const auto listener = haylen::lua::ContractValues::readCallback(L, 3, &pushCCoreEventsDelivery);
            const auto options = readCoreEventsListenOptions(L, 4, storage);
            client.listen(type, listener, options);
            return 0;
        });
        // clang-format on
    }

    static int emit(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EventsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto event = haylen::lua::ContractValues::readInstance(L, 2);
            const auto channel = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 3));
            const auto result = client.emit(event, channel);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int consume(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::core::EventsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.consume();
            return 0;
        });
        // clang-format on
    }

    static void pushCCoreEventsDelivery(lua_State* L, const void* value) {
        pushCoreEventsDelivery(L, haylen::core::EventsClient::Delivery::fromC(*static_cast<const HaylenCoreEventsDelivery*>(value)));
    }

    static void pushCoreEventsDelivery(lua_State* L, const haylen::core::EventsClient::Delivery& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::ContractValues::pushInstance(L, value.event);
        lua_setfield(L, -2, "event");
        haylen::lua::Stack::push(L, value.channel);
        lua_setfield(L, -2, "channel");
    }

    [[nodiscard]] static haylen::core::EventsClient::ListenOptions readCoreEventsListenOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::core::EventsClient::ListenOptions result;
        lua_getfield(L, table, "owner");
        if (!lua_isnil(L, -1)) {
            result.owner = haylen::lua::ContractValues::readOwner(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "priority");
        if (!lua_isnil(L, -1)) {
            result.priority = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "channel");
        if (!lua_isnil(L, -1)) {
            result.channel = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::core
