#pragma once

#include <lua.hpp>

#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"

namespace haylen::lua {

// The body of an asynchronous function of Lua whose work is one job, such as `meshTools.weldAsync`.
class AsyncJob final {
  public:
    AsyncJob() = delete;

    // Runs the work on the task pool and pushes the promise of what it returns, which `push(L, value)` pushes on the frame thread for every coroutine that awaits it. The `owner` and the `cancel` of the options at index give the promise up, under the name of the function.
    template <typename Work, typename Push> static int run(lua_State* L, int options, std::string_view function, Work&& work, Push push) {
        haylen::core::Engine& engine = Runtime::getEngine(L);
        const Promise promise(engine);
        using Value = std::invoke_result_t<Work>;

        // clang-format off
        engine.getJobs().run(std::forward<Work>(work), [promise, push = std::move(push)](haylen::core::JobSystem::Result<Value> result) {
            promise.settle(std::move(result), push);
        });
        // clang-format on
        promise.tie(L, options, function);
        promise.push(L);
        return 1;
    }
};

} // namespace haylen::lua
