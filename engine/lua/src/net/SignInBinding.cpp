#include "net/SignInBinding.hpp"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/net/NetPlugin.hpp"
#include "net/Failures.hpp"

namespace haylen::lua::net {

// Signs the player in with `signInAsync(authenticator, {parameters = map, owner = owner, cancel = cancellation})`, whose promise resolves with the account and rejects with the code `cancelled` when the player turned the sign-in down.
int SignInBinding::signInAsync(lua_State* L) {
    const std::string authenticator = lua::Stack::read<std::string>(L, 1);
    haylen::core::Variant parameters;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSignInOptions, lua::Promise::kTieOptions})) {
        if (fields->push("parameters")) {
            parameters = lua::VariantConverter::read(L, -1, haylen::core::Variant::Kind::Map);
            lua_pop(L, 1);
        }
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto signing = std::make_shared<haylen::core::LifetimeSource>();
    engine.getService<haylen::net::NetPlugin>().signIn(authenticator, parameters, signing->getLifetime(), [promise](const haylen::net::AuthenticatorClient::SignIn& signIn) { settle(promise, signIn); });
    promise.tie(L, 2, "net.signInAsync", [signing] { signing->end(); });
    promise.push(L);
    return 1;
}

int SignInBinding::signOut(lua_State* L) {
    const std::string authenticator = lua::Stack::read<std::string>(L, 1);
    lua::Runtime::getEngine(L).getService<haylen::net::NetPlugin>().signOut(authenticator);
    return 0;
}

// The answer lives only while the callback of the authenticator runs, so the account is copied before the coroutine resumes. A player that turned the sign-in down asked for it, so that rejection never stops the app.
void SignInBinding::settle(const lua::Promise& promise, const haylen::net::AuthenticatorClient::SignIn& signIn) {
    switch (signIn.outcome) {
    case haylen::net::AuthenticatorClient::Outcome::Cancelled:
        promise.rejectHandled(haylen::core::Failure{.code = "cancelled", .message = "The player turned the sign-in down.", .data = {}});
        return;
    case haylen::net::AuthenticatorClient::Outcome::Failed:
        promise.reject(haylen::core::Failure{.code = "failed", .message = std::string(signIn.message), .data = {}});
        return;
    case haylen::net::AuthenticatorClient::Outcome::SignedIn:
        break;
    }

    const std::string ticket(reinterpret_cast<const char*>(signIn.ticket.data()), signIn.ticket.size());
    const auto account = std::make_shared<const Account>(Account{.account = std::string(signIn.account), .name = std::string(signIn.name), .ticket = ticket});
    // clang-format off
    promise.resolveWith([account](lua_State* L) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, std::string_view(account->account));
        lua_setfield(L, -2, "account");
        lua::Stack::push(L, std::string_view(account->name));
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, std::string_view(account->ticket));
        lua_setfield(L, -2, "ticket");
    });
    // clang-format on
}

void SignInBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"signInAsync", &lua::Binding::native<&Failures::coded<&signInAsync>>},
        {"signOut", &lua::Binding::native<&Failures::coded<&signOut>>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::net
