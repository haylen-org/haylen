#pragma once

#include <lua.hpp>

#include <array>
#include <concepts>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/Table.hpp"

namespace varn::async {
class Promise;
}

namespace haylen::core {
class Engine;
}

namespace haylen::lua {

// A result that Lua waits for with `promise:await()` inside a coroutine. Native code creates it, returns it to Lua with `push` and settles it once. It may be settled from any thread while the engine runs, and the waiting coroutine resumes on the frame thread. The first of its settlement and the end of what `tie` tied it to wins, so a result that arrives after the call was given up does nothing.
class Promise final {
  public:
    // The keys that every asynchronous function takes in its options table for `tie`, which its own keys join in `Table::checkFields`.
    static constexpr std::array<std::string_view, 2> kTieOptions{"owner", "cancel"};

    explicit Promise(haylen::core::Engine& engine);

    // Checks the options table at index of a function whose options are only the keys of `tie`, which may be left out: it raises `Unknown option "<key>".` for any other key, and an error for an `owner` that cannot own things or a `cancel` that is no cancellation. A function with options of its own names them in `own`.
    static void checkOptions(lua_State* L, int index, Table::FieldNames own = {});

    // Returns whether the value at index is a promise of Varn, whoever created it.
    [[nodiscard]] static bool isPromise(lua_State* L, int index);

    void push(lua_State* L) const;

    // Ties the promise to the `owner` and the `cancel` of the options table at index, or to the default owner when the table names none, before the work starts. When either ends it first, `stop` stops the work, if the work can stop, and the promise rejects with the code `cancelled` and a message that names the function, which never stops the app. The index may hold `nil`, and the binding checks the other keys of the table.
    void tie(lua_State* L, int options, std::string_view function, std::function<void()> stop = {}) const;

    // Ties the promise as `tie` does, for work that goes on once it started, such as a write or a request to the system, and returns whether the work starts, which it does not for a cancellation that was cancelled before the call.
    [[nodiscard]] bool begin(lua_State* L, int options, std::string_view function) const;

    // Rejects the promise instead when Lua cannot hold the value, which JSON nested more than 128 levels deep cannot.
    void resolve(haylen::core::Json value) const;

    // The function runs on the frame thread when the coroutine resumes and pushes exactly one value.
    void resolveWith(std::function<void(lua_State* L)> pushValue) const;

    // Settles the promise with the result of a job on the frame thread: it rejects with the failure of a job that failed, as `reject` does, or resolves with the value the job made, which `pushValue(L, value)` pushes for every coroutine that awaits it.
    template <typename T, typename Push> void settle(haylen::core::Result<T> result, Push pushValue) const {
        if (!result.isOk()) {
            reject(std::move(result).getFailure());
            return;
        }

        const auto value = std::make_shared<const T>(std::move(result).getValue());
        resolveWith([pushValue = std::move(pushValue), value](lua_State* L) { pushValue(L, *value); });
    }

    // Settles the promise with the result of a call without a value, which Lua receives as `true`.
    void settle(haylen::core::Result<void> result) const;

    // Settle the promise with the result of a context whose error tells more than a code, such as `assets::LoadError`, as the ones above do.
    template <typename T, std::derived_from<haylen::core::FailureSource> Error, typename Push> void settle(haylen::core::Result<T, Error> result, Push pushValue) const {
        settle(result.isOk() ? haylen::core::Result<T>(std::move(result).getValue()) : haylen::core::Result<T>(result.getFailure().getFailure()), std::move(pushValue));
    }
    template <std::derived_from<haylen::core::FailureSource> Error> void settle(const haylen::core::Result<void, Error>& result) const {
        settle(result.isOk() ? haylen::core::Result<void>() : haylen::core::Result<void>(result.getFailure().getFailure()));
    }

    // Rejects with the failure of the code `failed` and the message. A rejection that nothing awaits or catches stops the app like a failed task, as `async.onFailure` receives it.
    void reject(std::string message) const;

    // Rejects like `reject` with a failure that reaches the app another way, such as through an error handler or the log, or that the app asked for, such as a cancellation, so the rejection never stops the app when nothing awaits it.
    void rejectHandled(std::string message) const;

    // Rejects with the failure from any thread, which Lua receives as the table `{code = code, message = message, data = data}`, the third result of `await` after the message, without `data` while it is null, and the handled one never stops the app when nothing awaits it, nor does `reject` with the code `core::Failure::kCancelled`, since the app gave that call up. The table of the failure lives in the Lua state, so the promise settles once the frame thread built it. Data that Lua cannot hold, which nests deeper than `JsonConverter::kMaxDepth`, stays out of the failure, whose message then says so.
    void reject(haylen::core::Failure failure) const;
    void rejectHandled(haylen::core::Failure failure) const;

    // Rejects with the table at the top of the stack, which describes the failure as `{code, message, data}` with anything else the app may act on, and pops it. Awaiters receive `nil`, the message and the table. They run on the frame thread, and the handled one never stops the app when nothing awaits it, like `rejectHandled`.
    void rejectFailure(lua_State* L) const;
    void rejectHandledFailure(lua_State* L) const;
    [[nodiscard]] bool isSettled() const;

  private:
    // The metatable name of the promises of Varn.
    static constexpr const char* kVarnType = "varn.Promise";

    static void pushFailure(lua_State* L, const haylen::core::Failure& failure);
    void rejectOnce(haylen::core::Failure failure, bool handled) const;
    static void rejectDescribed(const std::shared_ptr<varn::async::Promise>& target, haylen::core::Failure failure, bool handled);

    // Claims the settlement for the result, and returns false once the call was given up or settled before, so the result goes nowhere.
    [[nodiscard]] bool claim() const noexcept;

    std::shared_ptr<varn::async::Promise> promise;
    // Every promise has its call from the start, so a settlement on another thread never races `tie` for it.
    std::shared_ptr<Cancellation::Call> call;
};

} // namespace haylen::lua
