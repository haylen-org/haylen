#include "haylen/assets/LoadListeners.hpp"

#include <utility>

#include "haylen/core/FailureList.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::assets {

class LoadListeners::Listener final : public core::Connection::Link {
  public:
    Listener(Callback function, core::Lifetime lifetime) : callback(std::move(function)), owner(std::move(lifetime)) {}

    void call(const std::shared_ptr<void>& load) const {
        if (isConnected() && !blocked) {
            callback(load);
        }
    }

    void disconnect() override {
        connected = false;
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return connected && !owner.isEnded();
    }
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

  private:
    Callback callback;
    core::Lifetime owner;
    bool connected = true;
    bool blocked = false;
};

core::Connection LoadListeners::add(Callback callback, core::Lifetime owner) {
    return core::Connection(waiting.emplace_back(std::make_shared<Listener>(std::move(callback), std::move(owner))));
}

core::Connection LoadListeners::callLater(core::JobSystem& jobs, std::shared_ptr<void> load, Callback callback, core::Lifetime owner) {
    auto listener = std::make_shared<Listener>(std::move(callback), std::move(owner));
    jobs.postToFrame([listener, load = std::move(load)] { listener->call(load); });
    return core::Connection(listener);
}

void LoadListeners::call(const std::shared_ptr<void>& load) {
    core::FailureList failures;
    for (const std::shared_ptr<Listener>& listener : std::exchange(waiting, {})) {
        failures.attempt([&listener, &load] { listener->call(load); });
    }

    failures.raise();
}

} // namespace haylen::assets
