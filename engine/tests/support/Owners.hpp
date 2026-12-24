#pragma once

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::test {

// Makes the owners that the registrations of a test name, as a plugin makes one for what it registers. An owner lasts until the kernel ends.
class Owners final {
  public:
    [[nodiscard]] static HaylenOwner make(core::Engine& engine) {
        return make(engine.getKernel());
    }

    [[nodiscard]] static HaylenOwner make(core::Kernel& kernel) {
        return kernel.getLifetimes().create({.parent = 0, .next = nullptr});
    }
};

} // namespace haylen::test
