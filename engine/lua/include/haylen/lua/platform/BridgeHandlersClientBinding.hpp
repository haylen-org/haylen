// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `f78dd7439335caeebd4ef1397a53264cad50bb19421c05c2a9cdd47e256c4921`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedBridgeHandler.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/BridgeHandlersClient.hpp"

namespace haylen::lua::platform {

// The client of the service `haylen.platform.BridgeHandlers` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The handlers of the calls of apps that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which answer before the native parts of the platform on every platform. A method holds one handler at a time.
class BridgeHandlersClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.platform.BridgeHandlers";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"add", &add},
            {"remove", &remove},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeHandlersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto method = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto handler = readPlatformBridgeHandlerObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(method, handler, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::platform::BridgeHandlersClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto handler = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(handler);
            return 0;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::platform::BridgeHandlerClient readPlatformBridgeHandlerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.BridgeHandler", object)) {
            return haylen::platform::BridgeHandlerClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::platform::ScriptedBridgeHandler>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::BridgeHandlerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.BridgeHandler", true);
        return haylen::platform::BridgeHandlerClient();
    }
};

} // namespace haylen::lua::platform
