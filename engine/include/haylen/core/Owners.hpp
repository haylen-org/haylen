#pragma once

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

class Kernel;
class LifetimesService;

// The step between the two forms of an owner: the number that a call of the plugin contract names, and the `Lifetime` that every registration of C++ takes. A service that a plugin of C++ writes takes its own from the kernel of its engine, `engine.getKernel()`, and copies stay valid as long as the kernel. It works on every thread.
class Owners final {
  public:
    explicit Owners(Kernel& kernel) noexcept;

    // Returns the lifetime of an owner, which never ends for 0. A service reads it before it changes anything, so a refused call leaves nothing behind. Throws `ContractError` with `HAYLEN_RESULT_STALE` for an owner that ended or that the kernel never made.
    [[nodiscard]] Lifetime toLifetime(HaylenOwner owner) const;

    // Makes an owner that ends with a lifetime of C++, for the calls of the contract that take an owner.
    [[nodiscard]] HaylenOwner follow(const Lifetime& lifetime) const;

  private:
    LifetimesService* lifetimes;
};

} // namespace haylen::core
