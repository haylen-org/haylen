// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `1008e5a7b011b0d792b13478757c6e5c408efb8ada0318d17010301040e7d3b0`.
#pragma once

#include <array>
#include <lua.hpp>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/AuthenticatorClient.hpp"
#include "haylen/net/AuthenticatorProvider.hpp"

namespace haylen::lua::net {

// The provider of the interface `haylen.net.Authenticator` that a Lua table gives, calling the method of the table with the name of each function. A way to sign the player in that a plugin adds to `Authenticators` under a name, such as the account of a store or of a cloud service. The ticket of a sign-in proves the account to the backend of the game, which then lets the player in, such as with a connect token for its servers.
class ScriptedAuthenticatorProvider final : public haylen::net::AuthenticatorProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedAuthenticatorProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.net.Authenticator";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    void signIn(const haylen::core::Variant& options, HaylenCallback done) override {
        // clang-format off
        runMethod("signIn", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, options);
            haylen::lua::ContractValues::pushCallback(L, done, &callNetAuthenticatorSignIn);
            callCompleting(L, "signIn", 2, kNetAuthenticatorSignInFailure);
        });
        // clang-format on
    }

    void signOut() override {
        // clang-format off
        runMethod("signOut", [&](lua_State* L) {
            callMethod(L, 0, 0);
        });
        // clang-format on
    }

  private:
    static constexpr std::array<std::string_view, 2> kNetAuthenticatorSignInFailureStates{"failed", "cancelled"};
    static constexpr FailedAnswer kNetAuthenticatorSignInFailure{.holder = nullptr, .state = "outcome", .states = kNetAuthenticatorSignInFailureStates, .message = "message", .data = nullptr};

    static void callNetAuthenticatorSignIn(lua_State* L, int index, const haylen::core::ContractCallback& callback) {
        haylen::lua::ContractValues::Storage storage;
        const haylen::net::AuthenticatorClient::SignIn value = readNetAuthenticatorSignIn(L, index, storage);
        const HaylenNetAuthenticatorSignIn converted = haylen::net::AuthenticatorClient::SignIn::toC(value);
        callback.invoke(converted.header);
    }

    [[nodiscard]] static haylen::net::AuthenticatorClient::SignIn readNetAuthenticatorSignIn(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::net::AuthenticatorClient::SignIn result;
        lua_getfield(L, table, "outcome");
        if (!lua_isnil(L, -1)) {
            result.outcome = haylen::lua::Stack::read<haylen::net::AuthenticatorClient::Outcome>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "account");
        if (!lua_isnil(L, -1)) {
            result.account = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "name");
        if (!lua_isnil(L, -1)) {
            result.name = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "ticket");
        if (!lua_isnil(L, -1)) {
            result.ticket = haylen::lua::ContractValues::readBytes(L, -1, storage);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "message");
        if (!lua_isnil(L, -1)) {
            result.message = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        return result;
    }
};

} // namespace haylen::lua::net
