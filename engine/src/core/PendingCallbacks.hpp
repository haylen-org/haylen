#pragma once

#include <format>
#include <memory>
#include <string_view>
#include <utility>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The callbacks of the contract that wait for work which ends in a later frame, such as a decode or a read of pixels. Each one is invoked at most once and released on the frame thread, when its work ends or its owner does, whatever thread the work runs on, since the work holds only the handle.
class PendingCallbacks final {
  public:
    // Keeps a callback until `invoke`, `drop` or the end of its owner. Throws `ContractError` with `HAYLEN_RESULT_INVALID` for a callback without a function, with the name of the function of the contract that takes it.
    [[nodiscard]] HaylenHandle add(ContractCallback callback, const Lifetime& owner, std::string_view function) {
        if (!callback.isPresent()) {
            throw ContractError(HAYLEN_RESULT_INVALID, std::format("The function \"{}\" needs the callback that receives its result.", function));
        }

        return callbacks.add(std::make_shared<ContractCallback>(std::move(callback)), owner);
    }

    [[nodiscard]] bool isWaiting(HaylenHandle handle) const noexcept {
        return callbacks.find(handle) != nullptr;
    }

    // Invokes a callback that still waits and releases it.
    void invoke(HaylenHandle handle, const HaylenStruct& arguments) {
        if (const std::shared_ptr<ContractCallback> callback = take(handle)) {
            callback->invoke(arguments);
        }
    }

    // Releases a callback whose work never started.
    void drop(HaylenHandle handle) {
        static_cast<void>(take(handle));
    }

    void clear() {
        callbacks.clear();
    }

  private:
    [[nodiscard]] std::shared_ptr<ContractCallback> take(HaylenHandle handle) {
        const std::shared_ptr<ContractCallback>* found = callbacks.find(handle);
        if (found == nullptr) {
            return nullptr;
        }

        std::shared_ptr<ContractCallback> taken = *found;
        callbacks.remove(handle, "The callback");
        return taken;
    }

    OwnedEntries<std::shared_ptr<ContractCallback>> callbacks{[](const std::shared_ptr<ContractCallback>&) {}};
};

} // namespace haylen::core
