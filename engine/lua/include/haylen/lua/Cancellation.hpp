#pragma once

#include <lua.hpp>

#include <atomic>
#include <functional>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/lua/Type.hpp"

namespace haylen::lua {

// The cancellation that `haylen.newCancellation()` makes and that every asynchronous call takes in its option `cancel`. Cancelling it gives up every call that took it and has not finished, which then rejects with the code `cancelled`, and a call that takes a cancellation that was already cancelled gives up at once.
class Cancellation final {
  public:
    // The link of one asynchronous call, which gives the call up when its owner ends or its cancellation is cancelled while the call is still pending.
    class Call final : public haylen::core::Connection::Link {
      public:
        Call() = default;
        explicit Call(std::function<void()> onGiveUp);

        // Sets what giving the call up does, on the frame thread before anything can give it up.
        void setGiveUp(std::function<void()> value);

        // Sets the lifetime of the owner that the call belongs to, on the frame thread before the call starts. A collected owner hands its links back only at the end of the frame, so its lifetime, which ends at once, keeps a result that arrives in between from settling the call.
        void setOwner(haylen::core::Lifetime value);

        // Marks the call as settled from any thread, so a later end of its owner or its cancellation gives up nothing, and returns whether the call was still pending, which is false once it was given up, settled before or its owner ended.
        bool finish() noexcept;

        void disconnect() override;
        [[nodiscard]] bool isConnected() const noexcept override {
            return pending.load();
        }
        void setBlocked(bool) override {}
        [[nodiscard]] bool isBlocked() const noexcept override {
            return false;
        }

      private:
        std::function<void()> giveUp;
        haylen::core::Lifetime owner;
        std::atomic<bool> pending = true;
    };

    // Disconnects the link once the cancellation is cancelled, or at once when it already is.
    void add(std::shared_ptr<haylen::core::Connection::Link> link);
    void cancel();
    [[nodiscard]] bool isCancelled() const noexcept {
        return cancelled;
    }

    // Raises a Lua error unless the `owner` of the options table at index can own things and its `cancel` is a cancellation, so a call checks both before its work starts. The index may hold `nil`.
    static void check(lua_State* L, int options);

    // Ties the call to the `owner` and the `cancel` of the options table at index, or to the default owner when the table names no owner, so the end of the owner or the cancellation gives the call up. The index may hold `nil` or nothing for a call without options, and the binding checks the other keys of the table. A binding that pushes a value before it ties the call sets the top of its stack to the last argument first, so none of its values takes the place of the options.
    static void tie(lua_State* L, int options, const std::shared_ptr<Call>& call);

    // Returns whether the value at index is the failure of a cancellation, a table whose `code` is `cancelled`, which never stops the app.
    [[nodiscard]] static bool isFailure(lua_State* L, int index);

    // Pushes the failure that a call that was given up rejects with: the table `{code, message}` with the code `cancelled`.
    static void pushFailure(lua_State* L, std::string_view message);

  private:
    std::vector<std::shared_ptr<haylen::core::Connection::Link>> links;
    bool cancelled = false;
};

template <> struct Type<lua::Cancellation> {
    static constexpr const char* kName = "haylen.Cancellation";
    using Storage = std::shared_ptr<lua::Cancellation>;
};

} // namespace haylen::lua
