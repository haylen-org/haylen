// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `8493c695e8fd600ae974d9a910dff6f28dd294e48714c146d19b61a29e6e8852`.
#pragma once

#include <array>
#include <lua.hpp>
#include <memory>
#include <string>

#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/net/ScriptedAuthenticatorProvider.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorsClient.hpp"

namespace haylen::lua::net {

// The client of the service `haylen.net.Authenticators` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The authenticators that plugins add by name, which sign the player in.
class AuthenticatorsClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Authenticators";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 4> methods{{
            {"add", &add},
            {"remove", &remove},
            {"find", &find},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int add(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::AuthenticatorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto authenticator = readNetAuthenticatorObject(L, 3, storage);
            const auto owner = haylen::lua::ContractValues::readOwner(L, 4);
            storage.keepUntilEnd(L, owner);
            const auto result = client.add(name, authenticator, owner);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int remove(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::AuthenticatorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            const auto authenticator = haylen::lua::Stack::read<HaylenHandle>(L, 2);
            client.remove(authenticator);
            return 0;
        });
        // clang-format on
    }

    static int find(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::AuthenticatorsClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.find(name);
            haylen::lua::ContractValues::pushObject(L, result.getObject(), "haylen.net.Authenticator");
            return 1;
        });
        // clang-format on
    }

    [[nodiscard]] static haylen::net::AuthenticatorClient readNetAuthenticatorObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.net.Authenticator", object)) {
            return haylen::net::AuthenticatorClient(object);
        }
        if (lua_istable(L, index)) {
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
};

} // namespace haylen::lua::net
