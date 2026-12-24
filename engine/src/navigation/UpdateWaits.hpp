#pragma once

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Result.hpp"

namespace haylen::navigation {

// Those who wait until a navigation mesh of a plugin is up to date, in both dimensions. Each one hears the answer of the plugin once, or a failure in the next update of the mesh when the plugin released its callback without an answer, so nobody waits for a backend that let the call go. It lives on the frame thread, and nobody hears a mesh that is gone.
class UpdateWaits final {
  public:
    using Done = std::function<void(core::Result<void> result)>;

    // Makes the callback of the contract that hands the answer, the struct `Settled` of the mesh of a dimension, to the function while its owner lasts.
    template <typename Settled> [[nodiscard]] HaylenCallback wait(Done done, core::Lifetime owner) {
        const auto waiting = std::make_shared<Wait>(lost, std::move(done), std::move(owner));
        return core::ContractCallback::make<Settled>([waiting](const Settled& settled) { waiting->settle(settled.code, settled.message); });
    }

    // Whether a callback went without an answer since the last `deliver`.
    [[nodiscard]] bool isPending() const noexcept {
        return !lost->empty();
    }

    // Fails those whose callback went without an answer. A function may wait again, which joins the next delivery, and one that fails keeps no other from hearing.
    void deliver() {
        const std::vector<Entry> ended = std::exchange(*lost, {});
        core::FailureList failures;
        for (const Entry& entry : ended) {
            if (!entry.owner.isEnded()) {
                failures.attempt([&entry] { entry.done(core::Failure{.message = "The navigation backend of a plugin let the wait for its mesh go without an answer."}); });
            }
        }

        failures.raise();
    }

  private:
    struct Entry {
        Done done;
        core::Lifetime owner;
    };

    // One wait, which its callback holds, so it goes once the plugin released the callback.
    class Wait final {
      public:
        Wait(const std::shared_ptr<std::vector<Entry>>& list, Done function, core::Lifetime holder) : lost(list), entry{.done = std::move(function), .owner = std::move(holder)} {}

        Wait(const Wait&) = delete;
        Wait& operator=(const Wait&) = delete;

        ~Wait() {
            const std::shared_ptr<std::vector<Entry>> list = lost.lock();
            if (entry.done && list) {
                list->push_back(std::move(entry));
            }
        }

        // A failure that the ended owner no longer hears becomes an error of the engine, as one that nothing waits for does.
        void settle(std::string_view code, std::string_view message) {
            const Done done = std::exchange(entry.done, nullptr);
            if (!done) {
                return;
            }

            const bool failed = core::ContractFailure::isGiven(code, message);
            if (!entry.owner.isEnded()) {
                done(failed ? core::Result<void>(core::ContractFailure::read(code, std::string(message))) : core::Result<void>());
            } else if (failed) {
                throw std::runtime_error(core::ContractFailure::read(code, std::string(message)).message);
            }
        }

      private:
        std::weak_ptr<std::vector<Entry>> lost;
        Entry entry;
    };

    std::shared_ptr<std::vector<Entry>> lost = std::make_shared<std::vector<Entry>>();
};

} // namespace haylen::navigation
