#include "core/TaskBinding.hpp"

#include <optional>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"
#include "runtime/Task.hpp"

namespace haylen::lua::core {

// Runs `fn` as a task with `spawn(fn, {owner})` and returns the task. A task without an `owner` belongs to the default owner, and its errors reach the error screen with their stack while its promise rejects with them too.
int TaskBinding::spawn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    int owner = 0;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        lua::Table::checkFields(L, 2, {kSpawnFields});
        if (lua_getfield(L, 2, "owner") != LUA_TNIL) {
            lua::Owners::checkOwner(L, -1);
            owner = lua_gettop(L);
        }
    }

    if (owner == 0) {
        owner = lua::Owners::pushDefault(L);
    }

    lua_State* main = lua::Runtime::getMainThread(L);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    // clang-format off
    std::shared_ptr<lua::Task> task = lua::Task::start(L, 1, 0, owner, [main, promise](const std::optional<haylen::core::AppError>& error) {
        if (!error) {
            promise.resolveWith([](lua_State* state) { lua_pushboolean(state, 1); });
            return;
        }

        const haylen::core::Engine::PhaseScope scope(lua::Runtime::getEngine(main), haylen::core::Engine::Phase::Lifecycle);
        lua::Runtime::reportError(main, *error);
        promise.rejectHandled(error->what());
    }, [main, promise] {
        lua::Cancellation::pushFailure(main, "The task was cancelled.");
        promise.rejectHandledFailure(main);
    });
    // clang-format on

    lua::Userdata::emplace<Handle>(L, Handle{.work = std::move(task), .promise = promise});
    return 1;
}

int TaskBinding::cancel(lua_State* L) {
    lua::Userdata::check<Handle>(L, 1).work->cancel();
    return 0;
}

int TaskBinding::isActive(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Handle>(L, 1).work->isActive());
    return 1;
}

int TaskBinding::getPromise(lua_State* L) {
    lua::Userdata::check<Handle>(L, 1).promise.push(L);
    return 1;
}

void TaskBinding::install(lua_State* L) {
    lua::ClassBuilder<Handle>(L).function("cancel", &lua::Binding::native<&cancel>).property("active", &isActive).property("promise", &getPromise).install();
}

} // namespace haylen::lua::core
