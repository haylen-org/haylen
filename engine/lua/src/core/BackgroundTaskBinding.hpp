#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/core/BackgroundTasks.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua::core {

// Installs the class `haylen.BackgroundTask` of the tasks that the system runs the app for in the background, which the events of these tasks and `haylen.backgroundTasks` hand out.
class BackgroundTaskBinding final {
  public:
    // A task by its number, which outlives the task itself.
    struct Handle {
        std::uint64_t id = 0;
        std::string name;
    };

    static void install(lua_State* L);

    // Returns the background tasks that run now with `haylen.backgroundTasks()`.
    static int list(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kFinishFields{"succeeded"};

    static void pushStarted(lua_State* L, const haylen::core::Engine::BackgroundTaskStarted& event);
    static void pushEnded(lua_State* L, const haylen::core::Engine::BackgroundTaskEnded& event);

    static haylen::core::BackgroundTasks& getTasks(lua_State* L);
    static int finish(lua_State* L);
    static int getName(lua_State* L);
    static int getSeconds(lua_State* L);
    static int isActive(lua_State* L);
    static int isEqual(lua_State* L);
};

} // namespace haylen::lua::core

namespace haylen::lua {

template <> struct Type<lua::core::BackgroundTaskBinding::Handle> {
    static constexpr const char* kName = "haylen.BackgroundTask";
    using Storage = lua::core::BackgroundTaskBinding::Handle;
};

} // namespace haylen::lua
