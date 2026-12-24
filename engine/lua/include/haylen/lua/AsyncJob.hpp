#pragma once

#include <lua.hpp>

#include <memory>
#include <string_view>
#include <type_traits>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Type.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua {

// The body of an asynchronous function of Lua whose work is one job, such as `meshTools.weldAsync`.
class AsyncJob final {
  public:
    AsyncJob() = delete;

    // Runs the work on the task pool and pushes the promise of what it returns, which `push(L, value)` pushes on the frame thread for every coroutine that awaits it. The `owner` and the `cancel` of the options at index give the promise up, under the name of the function, and a call that is given up from the start runs no work.
    template <typename Work, typename Push> static int run(lua_State* L, int options, std::string_view function, Work&& work, Push push) {
        haylen::core::Engine& engine = Runtime::getEngine(L);
        const Promise promise(engine);
        promise.tie(L, options, function);
        promise.push(L);
        if (promise.isSettled()) {
            return 1;
        }

        using Value = std::invoke_result_t<Work>;
        // clang-format off
        engine.getJobs().run(std::forward<Work>(work), [promise, push = std::move(push)](haylen::core::Result<Value> result) {
            promise.settle(std::move(result), push);
        });
        // clang-format on
        return 1;
    }

    // Runs work that makes one value of a type whose userdata share it, and resolves with that value, so nothing that the job made is copied on the frame thread and every coroutine that awaits the promise gets the same object.
    template <SharedBound T, typename Work> static int share(lua_State* L, int options, std::string_view function, Work&& work) {
        // clang-format off
        return run(L, options, function, [work = std::forward<Work>(work)]() mutable {
            return std::make_shared<T>(work());
        }, &pushShared<T>);
        // clang-format on
    }

  private:
    template <SharedBound T> static void pushShared(lua_State* L, const std::shared_ptr<T>& value) {
        Userdata::emplace<T>(L, value);
    }
};

} // namespace haylen::lua
