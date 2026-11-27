#pragma once

#include <atomic>
#include <functional>
#include <memory>
#include <utility>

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

    // Returns a callback that calls the one given only while the lifetime has not ended, which a one-shot completion takes so it never reaches an owner that is gone. A lifetime without an owner returns the callback as it is.
    template <typename... Args> [[nodiscard]] std::function<void(Args...)> guard(std::function<void(Args...)> callback) const {
        if (!hasOwner()) {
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

    // Two lifetimes are equal when they come from the same lifetime of the same source, so a lifetime also names the object that owns it.
    friend bool operator==(const Lifetime& left, const Lifetime& right) noexcept {
        return left.state == right.state;
    }

  private:
    friend class LifetimeSource;

    struct State {
        std::atomic<bool> ended = false;
    };

    explicit Lifetime(std::shared_ptr<const State> value) noexcept : state(std::move(value)) {}

    std::shared_ptr<const State> state;
};

} // namespace haylen::core
