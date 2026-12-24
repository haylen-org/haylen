#pragma once

#include <format>
#include <memory>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedEntries.hpp"

namespace haylen::core {

// The callbacks of calls of the contract that answer in a later frame, such as a read of a file on the I/O pool, each kept until its answer or the end of its owner. The work holds only the handle of its callback, so every callback is released once on the frame thread, whatever thread the work ends on.
class PendingCallbacks final {
  public:
    // Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a callback without a function, with the name of the function of the contract that takes it, for a call that does nothing without its answer.
    static void require(const HaylenCallback& callback, std::string_view function) {
        if (callback.invoke == nullptr) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The function \"{}\" needs the callback that receives its result.", function));
        }
    }

    // Keeps the callback of a call under an owner and starts the work of the call with its handle. A call that fails to start releases its callback, and so does an owner that ended, which throws `ContractError` with `HAYLEN_RESULT_STALE`.
    template <typename Start> void begin(HaylenCallback callback, const LifetimesService& lifetimes, HaylenOwner owner, const Start& start) {
        auto held = std::make_shared<ContractCallback>(callback);
        const Lifetime lifetime = lifetimes.toLifetime(owner);
        const HaylenHandle handle = entries.add(std::move(held), lifetime);
        try {
            start(handle);
        } catch (...) {
            static_cast<void>(take(handle));
            throw;
        }
    }

    [[nodiscard]] bool isWaiting(HaylenHandle handle) const noexcept {
        return entries.find(handle) != nullptr;
    }

    // Hands the callback of a handle its answer and releases it, or drops the answer of a callback whose owner ended.
    template <typename Arguments> void answer(HaylenHandle handle, const Arguments& arguments) {
        const std::shared_ptr<ContractCallback> held = take(handle);
        if (held && held->isPresent()) {
            held->invoke(Arguments::toC(arguments).header);
        }
    }

    // Hands the callback of a handle an event before its answer, such as the progress of a load, or drops it once the owner ended.
    template <typename Arguments> void tell(HaylenHandle handle, const Arguments& arguments) {
        const std::shared_ptr<ContractCallback>* found = entries.find(handle);
        if (found == nullptr) {
            return;
        }

        // The callback may end its owner while it runs, so the call holds it.
        const std::shared_ptr<ContractCallback> held = *found;
        if (held->isPresent()) {
            held->invoke(Arguments::toC(arguments).header);
        }
    }

    // Releases every callback that waits, such as when the plugin that answers them stops.
    void clear() {
        entries.clear();
    }

  private:
    // The entry leaves before its callback runs, which may call again.
    [[nodiscard]] std::shared_ptr<ContractCallback> take(HaylenHandle handle) {
        const std::shared_ptr<ContractCallback>* found = entries.find(handle);
        if (found == nullptr) {
            return nullptr;
        }

        std::shared_ptr<ContractCallback> held = *found;
        entries.remove(handle, "The callback");
        return held;
    }

    OwnedEntries<std::shared_ptr<ContractCallback>> entries{[](const std::shared_ptr<ContractCallback>&) {}};
};

} // namespace haylen::core
