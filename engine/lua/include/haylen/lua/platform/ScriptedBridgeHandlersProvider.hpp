// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1ffa2c937711cb8301ddea937bc21ad822284e05be0216843b51f108c5a6803c`.
#pragma once

#include <exception>
#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/platform/ScriptedBridgeHandlerProvider.hpp"
#include "haylen/platform/BridgeHandlerClient.hpp"
#include "haylen/platform/BridgeHandlersProvider.hpp"

namespace haylen::lua::platform {

// The provider of the service `haylen.platform.BridgeHandlers` that a Lua table gives, calling the method of the table with the name of each function. The handlers of the calls of apps that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which answer before the native parts of the platform on every platform. A method holds one handler at a time.
class ScriptedBridgeHandlersProvider final : public haylen::platform::BridgeHandlersProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedBridgeHandlersProvider() noexcept : ScriptedProvider(kName) {}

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

    [[nodiscard]] haylen::platform::BridgeHandlerClient find(std::string_view method) noexcept override {
        haylen::platform::BridgeHandlerClient result{};
        try {
            // clang-format off
            runMethod("find", [&](lua_State* L) {
                haylen::lua::Stack::push(L, method);
                callMethod(L, 1, 1);
                result = lua_isnoneornil(L, -1) ? haylen::platform::BridgeHandlerClient() : readPlatformBridgeHandlerObject(L, -1, objects);
            });
            // clang-format on
        } catch (const std::exception& failure) {
            reportFailure(failure);
        }
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::platform::BridgeHandlerClient readPlatformBridgeHandlerObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.platform.BridgeHandler", object)) {
            return haylen::platform::BridgeHandlerClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.platform.BridgeHandler")) {
                return haylen::platform::BridgeHandlerClient(kept->getProvidedObject());
            }
            auto provider = std::make_unique<haylen::lua::platform::ScriptedBridgeHandlerProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::platform::BridgeHandlerClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.platform.BridgeHandler", true);
        return haylen::platform::BridgeHandlerClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::platform
