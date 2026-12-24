#pragma once

#include <cstddef>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/ScopedConnection.hpp"

namespace haylen::core {

// The callback of a registration under an owner, which is released once: when its owner ends, or with its holder when the holder goes first, which then leaves nothing of it in the owner. A callback that ends its own owner is released as soon as it returned, so it never runs with what it already freed. It lives on the frame thread, where the owners of the contract end.
class HeldCallback final {
  public:
    HeldCallback(const Lifetime& owner, ContractCallback value);

    HeldCallback(const HeldCallback&) = delete;
    HeldCallback& operator=(const HeldCallback&) = delete;

    // Whether the callback can still be invoked, which it cannot once its owner ended.
    [[nodiscard]] bool isPresent() const noexcept {
        return !ended && callback.isPresent();
    }

    // Calls the callback with its arguments, and throws its failure. The caller holds this object while the callback runs.
    void invoke(const HaylenStruct& arguments);

  private:
    void end() noexcept;

    ContractCallback callback;
    std::size_t calls = 0;
    bool ended = false;
    ScopedConnection ending;
};

} // namespace haylen::core
