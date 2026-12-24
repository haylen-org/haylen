#include "gpu/LentPacer.hpp"

namespace haylen::gpu {

// The receiver owns the lent object from here on and ends it with `release`.
GraphicsPacerClient LentPacer::lend(std::function<void()> due) {
    if (!due) {
        return {};
    }

    auto* lent = new LentPacer(std::move(due));
    return lent->getClient();
}

void LentPacer::play() {
    due();
}

void LentPacer::release() noexcept {
    delete this;
}

} // namespace haylen::gpu
