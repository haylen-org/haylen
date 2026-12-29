#include "runtime/Owners.hpp"

#include <algorithm>
#include <format>
#include <functional>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Task.hpp"
#include "toolkit/StackScope.hpp"

namespace haylen::lua {

void Owners::pushWeakTable(lua_State* L, const char* name, const char* mode) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, name) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua_createtable(L, 0, 1);
    lua_pushstring(L, mode);
    lua_setfield(L, -2, "__mode");
    lua_setmetatable(L, -2);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, name);
}

void Owners::checkOwner(lua_State* L, int index) {
    const int type = lua_type(L, index);
    if (type != LUA_TTABLE && type != LUA_TUSERDATA) {
        throw std::invalid_argument(std::format("An owner must be a table or a userdata, not {}.", luaL_typename(L, index)));
    }
}

int Owners::collectScope(lua_State* L) {
    auto* scope = static_cast<Scope*>(lua_touserdata(L, 1));

    // The collector may run in the middle of any Lua call, so what the owner held ends at the end of the frame instead of here, where cancel callbacks and to-be-closed variables could run Lua inside the collector.
    if (!scope->empty() && scope->queue != nullptr) {
        auto connections = std::make_shared<haylen::core::ConnectionScope>(std::move(scope->connections));
        // clang-format off
        scope->queue->post([connections, tasks = std::move(scope->tasks), links = std::move(scope->links)]() mutable {
            endHeld(std::move(tasks), std::move(links), *connections);
        });
        // clang-format on
    }

    scope->~Scope();
    lua_pushnil(L);
    lua_setmetatable(L, 1);
    return 0;
}

int Owners::pushDefault(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kDefault) != LUA_TTABLE) {
        lua_pop(L, 1);
        return 0;
    }

    return lua_gettop(L);
}

void Owners::swapDefault(lua_State* L, int index) {
    const int value = lua_absindex(L, index);
    lua_getfield(L, LUA_REGISTRYINDEX, kDefault);
    lua_pushvalue(L, value);
    lua_setfield(L, LUA_REGISTRYINDEX, kDefault);
}

Owners::DefaultScope::DefaultScope(lua_State* L, int owner) : state(L) {
    if (owner == 0) {
        lua_pushnil(L);
    } else {
        lua_pushvalue(L, owner);
    }

    swapDefault(L, -1);
    previous = Reference(L, -1);
    lua_pop(L, 2);
}

Owners::DefaultScope::~DefaultScope() {
    previous.push(state);
    swapDefault(state, -1);
    lua_pop(state, 2);
}

void Owners::pushFunctions(lua_State* L, int owner) {
    const int ownerIndex = lua_absindex(L, owner);
    pushWeakTable(L, kScopes, "k");
    lua_pushvalue(L, ownerIndex);
    lua_rawget(L, -2);
    if (readScope(L, -1) == nullptr) {
        lua_pop(L, 2);
        lua_pushnil(L);
        return;
    }

    lua_getiuservalue(L, -1, 1);
    lua_replace(L, -3);
    lua_pop(L, 1);
}

void Owners::pushScripts(lua_State* L) {
    if (lua_getfield(L, LUA_REGISTRYINDEX, kScripts) == LUA_TTABLE) {
        return;
    }

    lua_pop(L, 1);
    lua_newtable(L);
    lua_pushvalue(L, -1);
    lua_setfield(L, LUA_REGISTRYINDEX, kScripts);
}

// The scopes count in slot 0 of their table, which no owner takes since an owner is a table or a userdata.
Owners::Scope& Owners::pushScope(lua_State* L, int owner) {
    requireRunning(L);
    const int ownerIndex = lua_absindex(L, owner);
    pushWeakTable(L, kScopes, "k");
    lua_pushvalue(L, ownerIndex);
    lua_rawget(L, -2);
    if (Scope* const known = readScope(L, -1)) {
        lua_remove(L, -2);
        return *known;
    }

    lua_pop(L, 1);

    if (Userdata::newMetatable(L, kScopeType)) {
        lua_pushcfunction(L, &collectScope);
        lua_setfield(L, -2, "__gc");
    }

    lua_pop(L, 1);

    // The scope keeps the functions of the owner's listeners in its user value, reachable only through the owner.
    auto* scope = std::construct_at(static_cast<Scope*>(lua_newuserdatauv(L, sizeof(Scope), 1)));
    scope->queue = &Runtime::getEngine(L).getFrameQueue();
    luaL_setmetatable(L, kScopeType);
    lua_newtable(L);
    lua_setiuservalue(L, -2, 1);
    lua_rawgeti(L, -2, 0);
    scope->order = lua_tointeger(L, -1) + 1;
    lua_pop(L, 1);
    lua_pushinteger(L, scope->order);
    lua_rawseti(L, -3, 0);
    lua_pushvalue(L, ownerIndex);
    lua_pushvalue(L, -2);
    lua_rawset(L, -4);
    lua_remove(L, -2);
    return *scope;
}

// An owner with a finalizer, such as an object of the engine, stays a key of the weak table until the cycle after the one that collected its scope, and a collected scope has no metatable anymore.
Owners::Scope* Owners::readScope(lua_State* L, int index) {
    return static_cast<Scope*>(luaL_testudata(L, index, kScopeType));
}

Owners::Scope* Owners::findScope(lua_State* L, int owner) {
    const int ownerIndex = lua_absindex(L, owner);
    pushWeakTable(L, kScopes, "k");
    lua_pushvalue(L, ownerIndex);
    lua_rawget(L, -2);
    Scope* const scope = readScope(L, -1);
    lua_pop(L, 2);
    return scope;
}

std::shared_ptr<Owners::Function> Owners::readFunction(lua_State* L, int table, const char* name, int owner) {
    std::shared_ptr<Function> function;
    if (lua_getfield(L, table, name) != LUA_TNIL) {
        Table::requireType(L, name, LUA_TFUNCTION);
        function = std::make_shared<Function>(L, lua_gettop(L), owner);
    }

    lua_pop(L, 1);
    return function;
}

haylen::core::Lifetime Owners::getLifetime(lua_State* L, int owner) {
    checkOwner(L, owner);
    Scope& scope = pushScope(L, owner);
    lua_pop(L, 1);
    scope.lent = true;
    return scope.lifetime.getLifetime();
}

Owners::Listener Owners::readListener(lua_State* L, int function, int options, int fallback) {
    luaL_checktype(L, function, LUA_TFUNCTION);
    Listener listener = readOwner(L, options, fallback);
    listener.function = std::make_shared<Function>(L, function, listener.owner);
    return listener;
}

Owners::Listener Owners::readOwner(lua_State* L, int options, int fallback) {
    return readOwner(L, Options::find(L, options, {kListenerFields}), fallback);
}

Owners::Listener Owners::readOwner(lua_State* L, const std::optional<Options>& fields, int fallback) {
    Listener listener;
    listener.owner = pushOwner(L, fields);
    if (listener.owner == 0) {
        listener.owner = fallback;
    }

    if (listener.owner != 0) {
        listener.lifetime = getLifetime(L, listener.owner);
    }

    return listener;
}

std::shared_ptr<Owners::Function> Owners::readCallback(lua_State* L, const std::optional<Options>& fields, const char* name) {
    if (!fields || !fields->push(name)) {
        return nullptr;
    }

    const int function = lua_gettop(L);
    if (!lua_isfunction(L, function)) {
        throw std::runtime_error(std::format("The option \"{}\" must be a function, not {}.", name, luaL_typename(L, function)));
    }

    return std::make_shared<Function>(L, function, pushOwner(L, fields));
}

bool Owners::areEnding(lua_State* L) {
    const bool ending = lua_getfield(L, LUA_REGISTRYINDEX, kEnding) != LUA_TNIL;
    lua_pop(L, 1);
    return ending;
}

void Owners::requireRunning(lua_State* L) {
    if (areEnding(L)) {
        throw std::runtime_error("The app is stopping, so its scripts register no listener, timer, task or any other thing with an owner anymore.");
    }
}

// A binding reads the owner before it registers, so a registration of an app that stops fails before anything of the engine holds it.
int Owners::pushOwner(lua_State* L, const std::optional<Options>& fields) {
    const int named = pushNamedOwner(L, fields);
    return named != 0 ? named : pushDefault(L);
}

int Owners::pushNamedOwner(lua_State* L, const std::optional<Options>& fields) {
    requireRunning(L);
    if (!fields || !fields->push("owner")) {
        return 0;
    }

    checkOwner(L, -1);
    return lua_gettop(L);
}

void Owners::pushConnection(lua_State* L, const Listener& listener, haylen::core::Connection connection) {
    pushConnection(L, listener.owner, std::move(connection));
}

void Owners::pushConnection(lua_State* L, int owner, haylen::core::Connection connection) {
    add(L, owner, connection);
    Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    hold(L, owner);
}

void Owners::hold(lua_State* L, int owner) {
    if (owner == 0) {
        return;
    }

    const int object = lua_gettop(L);
    const int holder = lua_absindex(L, owner);
    if (pushDefault(L) != 0 && lua_rawequal(L, -1, holder) != 0) {
        pushWeakTable(L, kHeld, "k");
        lua_pushvalue(L, object);
        lua_pushvalue(L, holder);
        lua_rawset(L, -3);
    }

    lua_settop(L, object);
}

bool Owners::isHeld(lua_State* L, int owner, int object) {
    const StackScope stack(L);
    const int holder = lua_absindex(L, owner);
    const int held = lua_absindex(L, object);
    pushWeakTable(L, kHeld, "k");
    lua_pushvalue(L, held);
    return lua_rawget(L, -2) != LUA_TNIL && lua_rawequal(L, -1, holder) != 0;
}

Owners::Scope& Owners::pushHolder(lua_State* L, int owner) {
    if (owner != 0) {
        checkOwner(L, owner);
        lua_pushvalue(L, owner);
    } else {
        pushScripts(L);
    }

    return pushScope(L, -1);
}

void Owners::add(lua_State* L, int owner, haylen::core::Connection connection) {
    const StackScope stack(L);
    pushHolder(L, owner).connections.add(std::move(connection));
}

// Links that ended on their own leave the list whenever another joins it, since each one keeps what its call made, so an owner that lives for the whole app stays small.
void Owners::add(lua_State* L, int owner, std::shared_ptr<haylen::core::Connection::Link> link) {
    const StackScope stack(L);
    Scope& scope = pushHolder(L, owner);
    std::erase_if(scope.links, [](const std::shared_ptr<haylen::core::Connection::Link>& held) { return !held->isConnected(); });
    scope.links.push_back(std::move(link));
}

// Tasks that ended leave the list once it doubled, since an owner may run thousands at once and an ended one keeps nothing of the app.
void Owners::addTask(lua_State* L, int owner, const std::shared_ptr<Task>& task) {
    checkOwner(L, owner);
    Scope& scope = pushScope(L, owner);
    lua_pop(L, 1);
    if (scope.tasks.size() >= scope.sweepTasksAt) {
        std::erase_if(scope.tasks, [](const std::weak_ptr<Task>& held) { return held.expired() || !held.lock()->isActive(); });
        scope.sweepTasksAt = std::max(Scope::kTaskSweep, scope.tasks.size() * 2);
    }

    scope.tasks.push_back(task);
}

void Owners::setRetiring(lua_State* L, int owner, bool value) {
    Scope* const scope = findScope(L, owner);
    if (scope == nullptr) {
        return;
    }

    scope->lifetime.setRetiring(value);
    for (const std::shared_ptr<haylen::core::Connection::Link>& link : scope->links) {
        if (auto* const outside = dynamic_cast<RetiringLink*>(link.get())) {
            outside->setRetiring(value);
        }
    }
}

void Owners::release(lua_State* L, int owner) {
    if (Scope* scope = findScope(L, owner)) {
        scope->lent = false;
        scope->lifetime.restart();
        endHeld(std::exchange(scope->tasks, {}), std::exchange(scope->links, {}), scope->connections);
    }
}

// The scripts refuse registrations before the first scope ends, so one pass ends everything, also when the end of a task runs code of the app, such as its variables to close.
void Owners::releaseAll(lua_State* L) {
    lua_State* main = Runtime::getMainThread(L);
    // clang-format off
    const auto attempt = [main](const auto& step) {
        try {
            step();
        } catch (const std::exception& exception) {
            Runtime::reportError(main, exception);
        }
    };
    // clang-format on

    const StackScope stack(main);
    lua_pushboolean(main, 1);
    lua_setfield(main, LUA_REGISTRYINDEX, kEnding);
    const std::vector<Scope*> scopes = pushHolding(main);
    for (Scope* scope : scopes) {
        scope->lent = false;
        attempt([scope] { scope->lifetime.restart(); });
        attempt([scope] { cancelTasks(std::exchange(scope->tasks, {})); });
    }

    for (Scope* scope : scopes) {
        attempt([scope] { scope->connections.clear(); });
    }

    for (Scope* scope : scopes) {
        attempt([scope] { disconnectLinks(std::exchange(scope->links, {})); });
    }
}

std::vector<Owners::Scope*> Owners::pushHolding(lua_State* L) {
    std::vector<Scope*> scopes;
    lua_newtable(L);
    const int held = lua_gettop(L);
    pushWeakTable(L, kScopes, "k");
    lua_pushnil(L);
    while (lua_next(L, -2) != 0) {
        Scope* const scope = readScope(L, -1);
        if (scope != nullptr && (scope->lent || !scope->empty())) {
            scopes.push_back(scope);
            lua_pushvalue(L, -1);
            lua_rawseti(L, held, static_cast<lua_Integer>(scopes.size()));
        }

        lua_pop(L, 1);
    }

    lua_settop(L, held);
    std::ranges::sort(scopes, std::ranges::greater{}, &Scope::order);
    return scopes;
}

// Everything that an owner holds ends with it, also when the end of one of them fails, and the first failure is raised once all ended.
void Owners::cancelTasks(const std::vector<std::weak_ptr<Task>>& tasks) {
    haylen::core::FailureList failures;
    for (const std::weak_ptr<Task>& held : tasks) {
        if (const std::shared_ptr<Task> task = held.lock()) {
            failures.attempt([&task] { task->cancel(); });
        }
    }

    failures.raise();
}

void Owners::disconnectLinks(const std::vector<std::shared_ptr<haylen::core::Connection::Link>>& links) {
    haylen::core::FailureList failures;
    for (const std::shared_ptr<haylen::core::Connection::Link>& link : links) {
        failures.attempt([&link] { link->disconnect(); });
    }

    failures.raise();
}

void Owners::endHeld(std::vector<std::weak_ptr<Task>> tasks, std::vector<std::shared_ptr<haylen::core::Connection::Link>> links, haylen::core::ConnectionScope& connections) {
    haylen::core::FailureList failures;
    failures.attempt([&tasks] { cancelTasks(tasks); });
    failures.attempt([&connections] { connections.clear(); });
    failures.attempt([&links] { disconnectLinks(links); });
    failures.raise();
}

Owners::Function::Function(lua_State* L, int function, int owner) : state(Runtime::getMainThread(L)) {
    requireRunning(L);
    luaL_checktype(L, function, LUA_TFUNCTION);

    if (owner == 0) {
        strong = Reference(L, function);
        return;
    }

    checkOwner(L, owner);
    const int functionIndex = lua_absindex(L, function);
    pushScope(L, owner);
    const int scope = lua_gettop(L);

    // Keys come from a counter in slot 0 of the weak table, which numbers never leave.
    pushWeakTable(L, kFunctions, "v");
    const int functions = lua_gettop(L);
    lua_rawgeti(L, functions, 0);
    key = lua_tointeger(L, -1) + 1;
    lua_pop(L, 1);
    lua_pushinteger(L, key);
    lua_rawseti(L, functions, 0);
    lua_pushvalue(L, functionIndex);
    lua_rawseti(L, functions, key);

    lua_getiuservalue(L, scope, 1);
    lua_pushvalue(L, functionIndex);
    lua_rawseti(L, -2, key);
    lua_pop(L, 1);

    pushWeakTable(L, kFunctionScopes, "v");
    lua_pushvalue(L, scope);
    lua_rawseti(L, -2, key);
    lua_settop(L, scope - 1);
}

Owners::Function::~Function() {
    if (key == 0) {
        return;
    }

    lua_State* L = state;
    pushWeakTable(L, kFunctions, "v");
    lua_pushnil(L);
    lua_rawseti(L, -2, key);
    lua_pop(L, 1);

    pushWeakTable(L, kFunctionScopes, "v");
    if (lua_rawgeti(L, -1, key) == LUA_TUSERDATA) {
        lua_getiuservalue(L, -1, 1);
        lua_pushnil(L);
        lua_rawseti(L, -2, key);
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    lua_pushnil(L);
    lua_rawseti(L, -2, key);
    lua_pop(L, 1);
}

bool Owners::Function::push(lua_State* L) const {
    if (key == 0) {
        strong.push(L);
        return true;
    }

    pushWeakTable(L, kFunctions, "v");
    const bool present = lua_rawgeti(L, -1, key) == LUA_TFUNCTION;
    lua_remove(L, -2);
    if (!present) {
        lua_pop(L, 1);
    }

    return present;
}

} // namespace haylen::lua
