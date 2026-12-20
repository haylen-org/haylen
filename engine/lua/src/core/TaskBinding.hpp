#pragma once

#include <lua.hpp>

#include <array>
#include <memory>
#include <string_view>

#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"
#include "runtime/Task.hpp"

namespace haylen::lua::core {

// Installs the class `haylen.Task` of the tasks that `haylen.spawn` starts.
class TaskBinding final {
  public:
    // A task that `haylen.spawn` started, with the promise that resolves with `true` once the task finished and rejects when it fails or is cancelled.
    struct Handle {
        std::shared_ptr<lua::Task> task;
        lua::Promise promise;
    };

    static void install(lua_State* L);
    static int spawn(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kSpawnFields{"owner"};

    static int cancel(lua_State* L);
    static int isActive(lua_State* L);
    static int getPromise(lua_State* L);
};

} // namespace haylen::lua::core

namespace haylen::lua {

template <> struct Type<lua::core::TaskBinding::Handle> {
    static constexpr const char* kName = "haylen.Task";
    using Storage = lua::core::TaskBinding::Handle;
};

} // namespace haylen::lua
