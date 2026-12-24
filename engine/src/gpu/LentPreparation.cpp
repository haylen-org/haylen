#include "gpu/LentPreparation.hpp"

#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::gpu {

// The receiver owns the lent object from here on and ends it with `release`.
GraphicsPreparationClient LentPreparation::lend(Device::Preparation preparation) {
    if (preparation.isDone()) {
        return {};
    }

    auto* lent = new LentPreparation(std::move(preparation));
    return lent->getClient();
}

// A preparation that fails to tell counts as done, so nothing waits for it for good and the program that needs it tells why.
bool LentPreparation::isDone() noexcept {
    bool done = true;
    // clang-format off
    platform::BoundaryGuard::run("haylen.gpu.GraphicsPreparation.isDone", [&] { done = preparation.isDone(); });
    // clang-format on
    return done;
}

void LentPreparation::release() noexcept {
    delete this;
}

} // namespace haylen::gpu
