#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {

LifetimeSource::LifetimeSource() : state(std::make_shared<Lifetime::State>()) {}

LifetimeSource::~LifetimeSource() {
    end();
}

void LifetimeSource::end() noexcept {
    state->ended.store(true, std::memory_order_release);
}

void LifetimeSource::restart() {
    end();
    state = std::make_shared<Lifetime::State>();
}

} // namespace haylen::core
