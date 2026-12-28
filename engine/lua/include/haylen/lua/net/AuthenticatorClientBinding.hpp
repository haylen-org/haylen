// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `9e5e62971879c5e60807714dcc8829792ec03c25f9ca4999fb5a0843b070e0ae`.
#pragma once

#include <array>
#include <lua.hpp>

#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/AuthenticatorClient.hpp"

namespace haylen::lua::net {

// The client of the interface `haylen.net.Authenticator` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. A way to sign the player in that a plugin adds to `Authenticators` under a name, such as the account of a store or of a cloud service. The ticket of a sign-in proves the account to the backend of the game, which then lets the player in, such as with a connect token for its servers.
class AuthenticatorClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.net.Authenticator";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 3> methods{{
            {"signIn", &signIn},
            {"signOut", &signOut},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int signIn(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::AuthenticatorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto options = haylen::lua::VariantConverter::read(L, 2);
            const auto done = haylen::lua::ContractValues::readCallback(L, 3, &pushCNetAuthenticatorSignIn, storage);
            storage.handCallbacks();
            client.signIn(options, done);
            return 0;
        });
        // clang-format on
    }

    static int signOut(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::net::AuthenticatorClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            client.signOut();
            return 0;
        });
        // clang-format on
    }

    static void pushCNetAuthenticatorSignIn(lua_State* L, const void* value) {
        pushNetAuthenticatorSignIn(L, haylen::core::ContractStruct::read<haylen::net::AuthenticatorClient::SignIn>(value));
    }

    static void pushNetAuthenticatorSignIn(lua_State* L, const haylen::net::AuthenticatorClient::SignIn& value) {
        lua_createtable(L, 0, 5);
        haylen::lua::Stack::push(L, value.outcome);
        lua_setfield(L, -2, "outcome");
        haylen::lua::Stack::push(L, value.account);
        lua_setfield(L, -2, "account");
        haylen::lua::Stack::push(L, value.name);
        lua_setfield(L, -2, "name");
        haylen::lua::ContractValues::pushBytes(L, value.ticket);
        lua_setfield(L, -2, "ticket");
        haylen::lua::Stack::push(L, value.message);
        lua_setfield(L, -2, "message");
    }
};

} // namespace haylen::lua::net
