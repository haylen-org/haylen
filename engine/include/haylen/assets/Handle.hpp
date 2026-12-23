#pragma once

#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ScopedConnection.hpp"

namespace haylen::assets {

class Manager;

// The load of an asset that runs in the background, which `Manager::loadAsync` starts: it tells where the load stands and hands out the asset or the reason it failed. A handle holds the asset while it lives, and the load is given up once the last handle goes before it ends, so no callback runs and nothing stays in the cache.
template <typename T> class Handle final {
  public:
    [[nodiscard]] LoadState getState() const noexcept {
        return shared->state;
    }

    // The asset of a load that is ready. Throws the error of a load that failed, and `std::logic_error` while the load runs.
    [[nodiscard]] const T& get() const {
        if (shared->error) {
            throw *shared->error;
        }
        if (!shared->value) {
            throw std::logic_error("The asset is still loading. Wait for it with \"onDone\" before reading it.");
        }

        return *shared->value;
    }

    [[nodiscard]] const LoadError* getError() const noexcept {
        return shared->error ? &*shared->error : nullptr;
    }

    // Calls back on the frame thread once the load is ready or failed, or in a later frame for a load that ended already, unless the owner ended or the connection was disconnected by then.
    core::Connection onDone(std::function<void(const Handle&)> callback, core::Lifetime owner) const {
        auto listener = std::make_shared<Listener>(std::move(callback), std::move(owner));
        if (shared->state == LoadState::Loading) {
            shared->listeners.push_back(listener);
        } else {
            shared->jobs->postToFrame([listener, handle = *this] { listener->call(handle); });
        }

        return core::Connection(listener);
    }

  private:
    friend class Manager;

    // A callback that waits for the load, which ends with its owner or its connection.
    class Listener final : public core::Connection::Link {
      public:
        Listener(std::function<void(const Handle&)> function, core::Lifetime lifetime) : callback(std::move(function)), owner(std::move(lifetime)) {}

        void call(const Handle& handle) const {
            if (connected && !blocked && !owner.isEnded()) {
                callback(handle);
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
        std::function<void(const Handle&)> callback;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;
    };

    struct Shared {
        core::JobSystem* jobs = nullptr;
        LoadState state = LoadState::Loading;
        std::optional<T> value{};
        std::optional<LoadError> error{};
        std::vector<std::shared_ptr<Listener>> listeners{};
        core::ScopedConnection cancelling{};
    };

    explicit Handle(std::shared_ptr<Shared> state) : shared(std::move(state)) {}

    // Ends the load with the asset or the error, then calls the listeners that wait, which may start other loads, every one even when one fails, and throws the first failure once the last one ran.
    void settle(std::optional<T> value, std::optional<LoadError> error) const {
        shared->cancelling.disconnect();
        shared->state = value ? LoadState::Ready : LoadState::Failed;
        shared->value = std::move(value);
        shared->error = std::move(error);

        const std::vector<std::shared_ptr<Listener>> waiting = std::move(shared->listeners);
        shared->listeners.clear();
        std::exception_ptr failure;
        for (const std::shared_ptr<Listener>& listener : waiting) {
            try {
                listener->call(*this);
            } catch (const std::exception&) {
                failure = failure ? failure : std::current_exception();
            }
        }

        if (failure) {
            std::rethrow_exception(failure);
        }
    }

    std::shared_ptr<Shared> shared;
};

} // namespace haylen::assets
