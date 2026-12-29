#include "core/TaskBinding.hpp"

#include <memory>
#include <optional>
#include <utility>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/Owners.hpp"
#include "runtime/Task.hpp"

namespace haylen::lua::core {

// Runs `fn` as a task with `spawn(fn, {owner})` and returns the task, whose promise resolves with the first value of `fn`. A task without an `owner` belongs to the default owner, and its errors reach the error screen with their stack while its promise rejects with them too.
int TaskBinding::spawn(lua_State* L) {
    luaL_checktype(L, 1, LUA_TFUNCTION);
    const int owner = lua::Owners::pushOwner(L, lua::Options::find(L, 2, {kSpawnFields}));

    lua_State* main = lua::Runtime::getMainThread(L);
    const lua::Promise promise(lua::Runtime::getEngine(L));
    // clang-format off
    std::shared_ptr<lua::Task> task = lua::Task::start(L, 1, 0, owner, [main, promise](lua_State* finished, const std::optional<haylen::core::AppError>& error) {
        if (!error) {
            const auto value = std::make_shared<lua::Reference>(finished, -1);
            promise.resolveWith([value](lua_State* state) { value->push(state); });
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
    lua::Owners::hold(L, owner);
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
    lua::ClassBuilder<Handle>(L).function("cancel", &lua::Binding::native<&cancel>).property("active", &lua::Binding::native<&isActive>).property("promise", &lua::Binding::native<&getPromise>).install();
}

} // namespace haylen::lua::core
