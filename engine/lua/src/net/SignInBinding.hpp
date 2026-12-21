#pragma once

#include <lua.hpp>

#include <array>
#include <string>
#include <string_view>

#include "haylen/lua/Promise.hpp"
#include "haylen/net/AuthenticatorClient.hpp"

namespace haylen::lua::net {

// Signs the player in and out with the authenticators that plugins added by name.
class SignInBinding final {
  public:
    // Sets `signInAsync` and `signOut` on the module table at the top of the stack.
    static void addFunctions(lua_State* L);

  private:
    // A copy of a sign-in that succeeded, which outlives the answer of the authenticator until the coroutine that awaits it resumes.
    struct Account {
        std::string account;
        std::string name;
        std::string ticket;
    };

    static constexpr std::array<std::string_view, 1> kSignInOptions{"parameters"};

    static int signInAsync(lua_State* L);
    static int signOut(lua_State* L);
    static void settle(const lua::Promise& promise, const haylen::net::AuthenticatorClient::SignIn& signIn);
};

} // namespace haylen::lua::net
