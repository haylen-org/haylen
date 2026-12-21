// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4db7d112f47b9d2c7267795645954a3bf18334cc8bcb89254c757104d88701c3`.
#pragma once

#include <lua.hpp>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/BridgeHandlersProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.BridgeHandlers` that a Lua table gives, calling the method of the table with the name of each function. The handlers of the calls of apps that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which answer before the native parts of the platform on every platform. A method holds one handler at a time.
class ScriptedBridgeHandlers final : public haylen::platform::BridgeHandlersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBridgeHandlers() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.platform.BridgeHandlers";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenHandle add(std::string_view method, haylen::platform::BridgeHandlerClient handler, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, method);
            haylen::lua::ContractValues::pushObject(L, handler.getObject(), "haylen.platform.BridgeHandler", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle handler) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, handler);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }
};

} // namespace haylen::lua::platform
