#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <mutex>
#include <utility>
#include <vector>

#include "haylen/core/Connection.hpp"

namespace haylen::core {

class LifetimeSource;

// Tells whether the owner of something registered has ended, such as a scene, an autoload or any object that keeps a `LifetimeSource`. Everything that registers a callback, a timer, a tween or a job takes one as its owner and drops what it registered once the owner ended, so nothing runs for an owner that is gone. A lifetime made without a source belongs to no owner and never ends. Copying a lifetime allocates nothing, and any thread may read it.
class Lifetime final {
  public:
    Lifetime() = default;

    [[nodiscard]] bool isEnded() const noexcept {
        return state != nullptr && state->ended.load(std::memory_order_acquire);
    }

    // Whether the lifetime belongs to an owner, which a lifetime made without a source does not.
    [[nodiscard]] bool hasOwner() const noexcept {
        return state != nullptr;
    }

    // Whether the owner is about to end and gives up its names, as the owner of a module does while a hot reload runs the new code of the module. A registry that holds one entry for each name lets another entry take a name of such an owner, whose own entry answers again if the other one leaves first.
    [[nodiscard]] bool isRetiring() const noexcept {
        return state != nullptr && state->retiring.load(std::memory_order_acquire);
    }

    // Returns a callback that calls the one given only while the lifetime has not ended, which a one-shot completion takes so it never reaches an owner that is gone. A lifetime without an owner returns the callback as it is, and an empty callback stays empty.
    template <typename... Args> [[nodiscard]] std::function<void(Args...)> guard(std::function<void(Args...)> callback) const {
        if (!hasOwner() || !callback) {
            return callback;
        }

        // clang-format off
        return [lifetime = *this, callback = std::move(callback)](Args... args) {
            if (!lifetime.isEnded()) {
                callback(std::forward<Args>(args)...);
            }
        };
        // clang-format on
    }

    // Runs the action once the lifetime ends, on the thread that ends it, after the actions added before it, and returns the connection that removes it until it runs, also from an action that runs before it. The action runs at once on the calling thread when the lifetime already ended, and never for a lifetime without an owner. An action must not let an exception escape, since the end of a lifetime cannot fail.
    Connection onEnd(std::function<void()> action) const;

    // Two lifetimes are equal when they come from the same lifetime of the same source, so a lifetime also names the object that owns it.
    friend bool operator==(const Lifetime& left, const Lifetime& right) noexcept {
        return left.state == right.state;
    }

  private:
    friend class LifetimeSource;

    class Ending;

    // The actions are made on the first `onEnd`, so a lifetime that nothing waits for allocates no list.
    struct State {
        std::atomic<bool> ended = false;
        std::atomic<bool> retiring = false;
        std::mutex mutex;
        std::unique_ptr<std::vector<std::shared_ptr<Ending>>> actions;
    };

    explicit Lifetime(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    static void end(State& ending) noexcept;

    std::shared_ptr<State> state;
};

} // namespace haylen::core
