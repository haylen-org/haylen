// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e30f6f95a821a4308dc55690f836829a7143dbb94e25f254b6948fdada3274cb`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <memory>
#include <span>
#include <string>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/xr/ScriptedTrackingProvider.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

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
            haylen::lua::ContractValues::Storage storage;
            const auto mode = haylen::lua::Stack::read<haylen::xr::RuntimeClient::Mode>(L, 2);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCXrRuntimeSupport, storage);
            storage.handCallbacks();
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
            const auto events = haylen::lua::ContractValues::readCallback(L, 3, &pushCXrSessionEvent, storage);
            const auto tracking = readXrTrackingObject(L, 4, storage);
            storage.handCallbacks();
            const auto result = client.open(request, events, tracking);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.xr.Session");
            return 1;
        });
        // clang-format on
    }

    static void pushCXrRuntimeSupport(lua_State* L, const void* value) {
        pushXrRuntimeSupport(L, haylen::core::ContractStruct::read<haylen::xr::RuntimeClient::Support>(value));
    }

    static void pushCXrSessionEvent(lua_State* L, const void* value) {
        pushXrSessionEvent(L, haylen::core::ContractStruct::read<haylen::xr::SessionClient::Event>(value));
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
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1))); });
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::RuntimeClient::ActionBinding readXrRuntimeActionBinding(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::RuntimeClient::ActionBinding result;
        haylen::lua::ContractValues::readField(L, table, "action", [&] { result.action = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        haylen::lua::ContractValues::readField(L, table, "type", [&] { result.type = haylen::lua::Stack::read<haylen::xr::RuntimeClient::ActionType>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "handedness", [&] { result.handedness = haylen::lua::Stack::read<haylen::xr::SessionClient::Handedness>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "control", [&] { result.control = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)); });
        return result;
    }

    [[nodiscard]] static std::span<const HaylenXrRuntimeActionBinding> readXrRuntimeActionBindingList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenXrRuntimeActionBinding> items = storage.makeItems<HaylenXrRuntimeActionBinding>(count);
        const std::span<haylen::xr::RuntimeClient::ActionBinding> values = storage.makeItems<haylen::xr::RuntimeClient::ActionBinding>(count);
        for (std::size_t position = 0; position < count; ++position) {
            haylen::lua::ContractValues::readItem(L, table, position + 1, [&] { values[position] = readXrRuntimeActionBinding(L, -1, storage); });
            items[position] = haylen::xr::RuntimeClient::ActionBinding::toC(values[position]);
        }
        return items;
    }

    [[nodiscard]] static haylen::xr::RuntimeClient::Request readXrRuntimeRequest(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::xr::RuntimeClient::Request result;
        haylen::lua::ContractValues::readField(L, table, "mode", [&] { result.mode = haylen::lua::Stack::read<haylen::xr::RuntimeClient::Mode>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "space", [&] { result.space = haylen::lua::Stack::read<haylen::xr::SessionClient::Space>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "required", [&] { result.required = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "optional", [&] { result.optional = readStringList(L, -1, storage); });
        haylen::lua::ContractValues::readField(L, table, "actions", [&] { result.actions = readXrRuntimeActionBindingList(L, -1, storage); });
        return result;
    }

    [[nodiscard]] static haylen::xr::TrackingClient readXrTrackingObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.xr.Tracking", object)) {
            return haylen::xr::TrackingClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::xr::ScriptedTrackingProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.xr.Tracking", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::xr::TrackingClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.xr.Tracking");
        return haylen::xr::TrackingClient();
    }
};

} // namespace haylen::lua::xr
