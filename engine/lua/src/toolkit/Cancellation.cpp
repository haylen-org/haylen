#include "haylen/lua/Cancellation.hpp"

#include <string_view>
#include <utility>

#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua {

Cancellation::Call::Call(std::function<void()> onGiveUp) : giveUp(std::move(onGiveUp)) {}

void Cancellation::Call::setGiveUp(std::function<void()> value) {
    giveUp = std::move(value);
}

bool Cancellation::Call::finish() noexcept {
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

// A call that a link gives up settles at once, so the links leave the list before they run.
void Cancellation::cancel() {
    cancelled = true;
    for (const std::shared_ptr<haylen::core::Connection::Link>& link : std::exchange(links, {})) {
        link->disconnect();
    }
}

void Cancellation::tie(lua_State* L, int options, const std::shared_ptr<Call>& call) {
    const int table = lua_absindex(L, options);
    const StackScope scope(L);
    int owner = 0;
    if (lua_istable(L, table) && lua_getfield(L, table, "owner") != LUA_TNIL) {
        Owners::checkOwner(L, -1);
        owner = lua_gettop(L);
    }

    if (owner == 0) {
        owner = Owners::pushDefault(L);
    }

    if (owner != 0) {
        Owners::add(L, owner, call);
    }

    if (lua_istable(L, table) && lua_getfield(L, table, "cancel") != LUA_TNIL) {
        Userdata::checkShared<Cancellation>(L, -1)->add(call);
    }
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
    lua_createtable(L, 0, 2);
    Stack::push(L, message);
    lua_setfield(L, -2, "message");
    lua_pushliteral(L, "cancelled");
    lua_setfield(L, -2, "code");
}

} // namespace haylen::lua
