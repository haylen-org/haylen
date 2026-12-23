#include "haylen/core/Lifetime.hpp"

#include <algorithm>
#include <utility>

namespace haylen::core {

// One action that waits for the end of a lifetime, which its connection removes before the end and blocks so the end skips it.
class Lifetime::Ending final : public Connection::Link {
  public:
    Ending(std::weak_ptr<State> owner, std::function<void()> action) : state(std::move(owner)), callback(std::move(action)) {}

    // An action that another one of the same end disconnected first stays silent.
    void run() {
        if (isConnected() && !isBlocked()) {
            callback();
        }

        connected.store(false, std::memory_order_release);
    }

    // The action leaves the list under the lock and is destroyed after it, since what it holds, such as a callback of a plugin, may reach the lifetime again as it goes.
    void disconnect() override {
        connected.store(false, std::memory_order_release);
        const std::shared_ptr<State> owner = state.lock();
        if (owner == nullptr) {
            return;
        }

        std::shared_ptr<Ending> removed;
        {
            const std::scoped_lock lock(owner->mutex);
            if (owner->actions == nullptr) {
                return;
            }

            std::vector<std::shared_ptr<Ending>>& actions = *owner->actions;
            const auto found = std::ranges::find_if(actions, [this](const std::shared_ptr<Ending>& action) { return action.get() == this; });
            if (found == actions.end()) {
                return;
            }

            removed = std::move(*found);
            actions.erase(found);
        }
    }

    [[nodiscard]] bool isConnected() const noexcept override {
        return connected.load(std::memory_order_acquire);
    }

    void setBlocked(bool value) override {
        blocked.store(value, std::memory_order_release);
    }

    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked.load(std::memory_order_acquire);
    }

  private:
    std::weak_ptr<State> state;
    std::function<void()> callback;
    std::atomic<bool> connected = true;
    std::atomic<bool> blocked = false;
};

// The end is marked before the list is taken under the lock, so an action that `onEnd` adds at the same time is either in the list or sees the end and runs at once.
Connection Lifetime::onEnd(std::function<void()> action) const {
    if (state == nullptr) {
        return {};
    }

    {
        const std::scoped_lock lock(state->mutex);
        if (!state->ended.load(std::memory_order_acquire)) {
            if (state->actions == nullptr) {
                state->actions = std::make_unique<std::vector<std::shared_ptr<Ending>>>();
            }

            auto ending = std::make_shared<Ending>(state, std::move(action));
            state->actions->push_back(ending);
            return Connection(ending);
        }
    }

    action();
    return {};
}

// The actions run outside the lock, so an action may add to or disconnect from the lifetime that ends.
void Lifetime::end(State& ending) noexcept {
    if (ending.ended.exchange(true, std::memory_order_acq_rel)) {
        return;
    }

    std::unique_ptr<std::vector<std::shared_ptr<Ending>>> actions;
    {
        const std::scoped_lock lock(ending.mutex);
        actions = std::move(ending.actions);
    }

    if (actions == nullptr) {
        return;
    }

    for (const std::shared_ptr<Ending>& action : *actions) {
        action->run();
    }
}

} // namespace haylen::core
