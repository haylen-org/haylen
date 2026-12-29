#pragma once

#include <lua.hpp>

#include <functional>
#include <memory>
#include <optional>

#include "haylen/core/AppError.hpp"
#include "runtime/Work.hpp"

namespace haylen::lua {

// A Lua function that runs in a coroutine of its own, waits on promises with `:await()` like a task of `async.spawn` and can be cancelled like one. A function that returns a promise finishes once the promise settles.
class Task final : public Work, public std::enable_shared_from_this<Task> {
  public:
    // Receives the error of a task that failed, or nothing once it finished, when the first value of its function, or the value of the promise that the function returned, stands at the top of the stack of the state.
    using Completion = std::function<void(lua_State* L, const std::optional<haylen::core::AppError>& error)>;

    // Runs once when the task stops before it finished: when `cancel` stops it, or when its code raises the failure of a cancellation, a table whose `code` is `cancelled`.
    using Cancelled = std::function<void()>;

    Task(lua_State* L, Completion onFinish, Cancelled onCancel);
    ~Task() override;

    Task(const Task&) = delete;
    Task& operator=(const Task&) = delete;

    // Runs the function at index with the given number of arguments above it until it first waits. An owner index other than 0 gives the task to that owner before it runs, so a task that releases its own owner stops too. A task without `onCancel` reports a raised cancellation to `onFinish` as an error like any other.
    static std::shared_ptr<Task> start(lua_State* L, int function, int arguments, int owner, Completion onFinish, Cancelled onCancel = {});

    // Stops the task for good the way `task.cancel()` of Varn stops a task: its code never runs again, even when a promise it waits for settles later, and its coroutine closes, which runs its pending to-be-closed variables. A task cancelled while its own code runs stops at its next wait.
    void cancel() override;
    [[nodiscard]] bool isActive() const noexcept override {
        return !finished && !cancelled;
    }

  private:
    friend class Runtime;

    static constexpr const char* kHolderType = "haylen.TaskHolder";
    static constexpr lua_KContext kCalled = 0;
    static constexpr lua_KContext kAwaited = 1;

    static int body(lua_State* L);
    static int handleMessage(lua_State* L);
    static int continueBody(lua_State* L, int status, lua_KContext context);
    static int collectHolder(lua_State* L);

    void run(lua_State* L, int function, int arguments);
    void finish(lua_State* L, const std::optional<haylen::core::AppError>& error);
    void stopCancelled();
    void release() noexcept;

    lua_State* main;
    lua_State* thread = nullptr;
    int threadReference = LUA_NOREF;
    Completion completion;
    Cancelled cancellation;
    bool cancelled = false;
    bool finished = false;
};

} // namespace haylen::lua
