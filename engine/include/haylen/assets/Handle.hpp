#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/LoadListeners.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"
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
        if (!shared->result) {
            throw std::logic_error("The asset is still loading. Wait for it with \"onDone\" before reading it.");
        }

        if (!shared->result->isOk()) {
            throw shared->result->getFailure();
        }

        return shared->result->getValue();
    }

    [[nodiscard]] const LoadError* getError() const noexcept {
        return shared->state == LoadState::Failed ? &shared->result->getFailure() : nullptr;
    }

    // Calls back on the frame thread once the load is ready or failed, or in a later frame for a load that ended already, unless the owner ended or the connection was disconnected by then.
    core::Connection onDone(std::function<void(const Handle&)> callback, core::Lifetime owner) const {
        auto notify = [callback = std::move(callback)](const std::shared_ptr<void>& load) { callback(Handle(std::static_pointer_cast<Shared>(load))); };
        if (shared->state == LoadState::Loading) {
            return shared->listeners.add(std::move(notify), std::move(owner));
        }

        return LoadListeners::callLater(*shared->jobs, shared, std::move(notify), std::move(owner));
    }

  private:
    friend class Manager;

    struct Shared {
        core::JobSystem* jobs = nullptr;
        LoadState state = LoadState::Loading;
        std::optional<core::Result<T, LoadError>> result{};
        LoadListeners listeners{};
        core::ScopedConnection cancelling{};
    };

    explicit Handle(std::shared_ptr<Shared> state) : shared(std::move(state)) {}

    // Ends the load with the asset or the error, then calls the listeners that wait, as `LoadListeners::call` does.
    void settle(core::Result<T, LoadError> result) const {
        shared->cancelling.disconnect();
        shared->state = result.isOk() ? LoadState::Ready : LoadState::Failed;
        shared->result = std::move(result);
        shared->listeners.call(shared);
    }

    std::shared_ptr<Shared> shared;
};

} // namespace haylen::assets
