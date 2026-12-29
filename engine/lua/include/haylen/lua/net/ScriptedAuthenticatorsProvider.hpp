// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `e324053d36e8761782d787eb84bea980e68263373091ffb71fe6c7d255c4950e`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedAuthenticatorProvider.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorsProvider.hpp"

namespace haylen::lua::net {

// The provider of the service `haylen.net.Authenticators` that a Lua table gives, calling the method of the table with the name of each function. The authenticators that plugins add by name, which sign the player in.
class ScriptedAuthenticatorsProvider final : public haylen::net::AuthenticatorsProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAuthenticatorsProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Authenticators";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"add", "remove", "find"});
    }

    HaylenHandle add(std::string_view name, haylen::net::AuthenticatorClient authenticator, HaylenOwner owner) override {
        haylen::lua::ContractValues::Lent lent;
        HaylenHandle result{};
        // clang-format off
        runMethod("add", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            haylen::lua::ContractValues::pushObject(L, authenticator.getObject(), "haylen.net.Authenticator", &lent);
            haylen::lua::ContractValues::pushOwner(L, owner);
            callMethod(L, 3, 1);
            result = haylen::lua::Stack::read<HaylenHandle>(L, -1);
        });
        // clang-format on
        return result;
    }

    void remove(HaylenHandle authenticator) override {
        // clang-format off
        runMethod("remove", [&](lua_State* L) {
            haylen::lua::Stack::push(L, authenticator);
            callMethod(L, 1, 0);
        });
        // clang-format on
    }

    [[nodiscard]] haylen::net::AuthenticatorClient find(std::string_view name) override {
        haylen::net::AuthenticatorClient result{};
        // clang-format off
        runMethod("find", [&](lua_State* L) {
            haylen::lua::Stack::push(L, name);
            callMethod(L, 1, 1);
            result = readNetAuthenticatorObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::net::AuthenticatorClient readNetAuthenticatorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Authenticator", object)) {
            return haylen::net::AuthenticatorClient(object);
        }
        if (lua_istable(L, index)) {
            if (haylen::lua::ScriptedProvider* kept = storage.findProvider(L, index, "haylen.net.Authenticator")) {
                return haylen::net::AuthenticatorClient(kept->getProvidedObject());
            }
            auto provider = std::make_unique<haylen::lua::net::ScriptedAuthenticatorProvider>();
            if (const std::string missing = provider->findMissing(L, index); !missing.empty()) {
                haylen::lua::ContractValues::refuseIncomplete(L, index, "haylen.net.Authenticator", missing);
            }
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepProvider(std::move(provider));
            return haylen::net::AuthenticatorClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.net.Authenticator");
        return haylen::net::AuthenticatorClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::net
