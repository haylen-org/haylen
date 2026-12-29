#include "core/BackgroundTaskBinding.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include "core/EventsBinding.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::core {

haylen::core::BackgroundTasks& BackgroundTaskBinding::getTasks(lua_State* L) {
    return lua::Runtime::getEngine(L).getKernel().getBackgroundTasks();
}

int BackgroundTaskBinding::list(lua_State* L) {
    std::vector<haylen::core::BackgroundTasks::Running> running;
    getTasks(L).read(running);
    lua_createtable(L, static_cast<int>(running.size()), 0);
    for (std::size_t index = 0; index < running.size(); ++index) {
        lua::Userdata::emplace<Handle>(L, Handle{.id = running[index].id, .name = running[index].name});
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

void BackgroundTaskBinding::pushStarted(lua_State* L, const haylen::core::Engine::BackgroundTaskStarted& event) {
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<Handle>(L, Handle{.id = event.task, .name = std::string(event.name)});
    lua_setfield(L, -2, "task");
    lua::Stack::push(L, event.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, event.seconds);
    lua_setfield(L, -2, "seconds");
}

void BackgroundTaskBinding::pushEnded(lua_State* L, const haylen::core::Engine::BackgroundTaskEnded& event) {
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<Handle>(L, Handle{.id = event.task, .name = std::string(event.name)});
    lua_setfield(L, -2, "task");
    lua::Stack::push(L, event.name);
    lua_setfield(L, -2, "name");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::core::BackgroundTasks::End>::name(event.reason));
    lua_setfield(L, -2, "reason");
}

// Tells the system that the app finished the task with `task:finish({succeeded})` and returns `false` for a task that ended already, such as one whose time the system took back, whose end the app hears with `backgroundTaskEnded`.
int BackgroundTaskBinding::finish(lua_State* L) {
    const Handle& task = lua::Userdata::check<Handle>(L, 1);
    bool succeeded = true;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kFinishFields})) {
        fields->read("succeeded", succeeded);
    }

    lua::Stack::push(L, getTasks(L).finish(task.id, succeeded));
    return 1;
}

int BackgroundTaskBinding::getName(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<Handle>(L, 1).name);
    return 1;
}

// The seconds that the task has left, and 0 once it ended.
int BackgroundTaskBinding::getSeconds(lua_State* L) {
    const std::uint64_t id = lua::Userdata::check<Handle>(L, 1).id;
    std::vector<haylen::core::BackgroundTasks::Running> running;
    getTasks(L).read(running);
    const auto found = std::ranges::find(running, id, &haylen::core::BackgroundTasks::Running::id);
    lua::Stack::push(L, found == running.end() ? 0.0F : found->seconds);
    return 1;
}

int BackgroundTaskBinding::isActive(lua_State* L) {
    const std::uint64_t id = lua::Userdata::check<Handle>(L, 1).id;
    std::vector<haylen::core::BackgroundTasks::Running> running;
    getTasks(L).read(running);
    lua::Stack::push(L, std::ranges::find(running, id, &haylen::core::BackgroundTasks::Running::id) != running.end());
    return 1;
}

int BackgroundTaskBinding::isEqual(lua_State* L) {
    const Handle* first = lua::Userdata::test<Handle>(L, 1);
    const Handle* second = lua::Userdata::test<Handle>(L, 2);
    lua::Stack::push(L, first != nullptr && second != nullptr && first->id == second->id);
    return 1;
}

void BackgroundTaskBinding::install(lua_State* L) {
    EventsBinding::addPayload<haylen::core::Engine::BackgroundTaskStarted>(&pushStarted);
    EventsBinding::addPayload<haylen::core::Engine::BackgroundTaskEnded>(&pushEnded);
    lua::ClassBuilder<Handle>(L).function("finish", &lua::Binding::native<&finish>).property("name", &lua::Binding::native<&getName>).property("seconds", &lua::Binding::native<&getSeconds>).property("active", &lua::Binding::native<&isActive>).meta("__eq", &lua::Binding::native<&isEqual>).install();
}

} // namespace haylen::lua::core
