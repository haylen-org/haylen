#include "haylen/lua/Cancellation.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/lua/CodedError.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua {

Cancellation::Call::Call(std::function<void()> onGiveUp) : giveUp(std::move(onGiveUp)) {}

void Cancellation::Call::setGiveUp(std::function<void()> value) {
    giveUp = std::move(value);
}

void Cancellation::Call::setOwner(haylen::core::Lifetime value) {
    owner = std::move(value);
}

// A call whose owner ended stays pending, so the end of the frame gives it up and it rejects as cancelled.
bool Cancellation::Call::finish() noexcept {
    if (owner.isEnded()) {
        return false;
    }

    return pending.exchange(false);
}

// A call that settles on another thread at the same time either finishes first or is given up, never both.
void Cancellation::Call::disconnect() {
    if (!pending.exchange(false)) {
        return;
    }

    giveUp();
}

// Links whose calls settled leave the list whenever another joins it, so a cancellation that the app keeps for many calls stays small.
void Cancellation::add(std::shared_ptr<haylen::core::Connection::Link> link) {
    if (cancelled) {
        link->disconnect();
        return;
    }

    std::erase_if(links, [](const std::shared_ptr<haylen::core::Connection::Link>& held) { return !held->isConnected(); });
    links.push_back(std::move(link));
}

// A call that a link gives up settles at once, so the links leave the list before they run, and a call whose work fails to stop keeps no other from ending.
void Cancellation::cancel() {
    cancelled = true;
    haylen::core::FailureList failures;
    for (const std::shared_ptr<haylen::core::Connection::Link>& link : std::exchange(links, {})) {
        failures.attempt([&link] { link->disconnect(); });
    }

    failures.raise();
}

void Cancellation::check(lua_State* L, int options) {
    if (!lua_istable(L, options)) {
        return;
    }

    const int table = lua_absindex(L, options);
    if (Options::unchecked(L, table).push("owner")) {
        Owners::checkOwner(L, -1);
        lua_pop(L, 1);
    }

    if (lua_getfield(L, table, "cancel") != LUA_TNIL) {
        if (luaL_testudata(L, -1, Type<Cancellation>::kName) == nullptr) {
            throw std::runtime_error(std::format("The option \"cancel\" takes a \"{}\", which \"haylen.newCancellation\" makes, not a {}.", Type<Cancellation>::kName, luaL_typename(L, -1)));
        }

        static_cast<void>(Userdata::checkShared<Cancellation>(L, -1));
    }

    lua_pop(L, 1);
}

// A call that starts while the scripts of the app end, such as the save of a variable that closes with its task, runs to its end without an owner, since it ends by itself and nothing of the app waits for it. The owner that this pushes may take the index of the options that a call left out, so whether the call has options is read before. The stack goes back to its top by hand, since a scope that restores it while a Lua error unwinds would drop the error.
void Cancellation::tie(lua_State* L, int options, const std::shared_ptr<Call>& call) {
    check(L, options);
    const int table = lua_absindex(L, options);
    const int top = lua_gettop(L);
    const bool given = lua_istable(L, table);
    const std::optional<Options> fields = given ? std::optional<Options>(Options::unchecked(L, table)) : std::nullopt;
    const int owner = Owners::areEnding(L) ? 0 : Owners::pushOwner(L, fields);
    if (owner != 0) {
        call->setOwner(Owners::getLifetime(L, owner));
        Owners::add(L, owner, call);
    }

    if (given && lua_getfield(L, table, "cancel") != LUA_TNIL) {
        Userdata::checkShared<Cancellation>(L, -1)->add(call);
    }

    lua_settop(L, top);
}

bool Cancellation::isFailure(lua_State* L, int index) {
    if (!lua_istable(L, index)) {
        return false;
    }

    lua_getfield(L, index, "code");
    const bool cancelledCode = lua_type(L, -1) == LUA_TSTRING && std::string_view(lua_tostring(L, -1)) == "cancelled";
    lua_pop(L, 1);
    return cancelledCode;
}

void Cancellation::pushFailure(lua_State* L, std::string_view message) {
    CodedError::push(L, "cancelled", message, {});
}

} // namespace haylen::lua
