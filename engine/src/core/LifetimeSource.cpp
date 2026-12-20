#include "haylen/core/LifetimeSource.hpp"

namespace haylen::core {

LifetimeSource::LifetimeSource() : state(std::make_shared<Lifetime::State>()) {}

LifetimeSource::~LifetimeSource() {
    end();
}

void LifetimeSource::end() noexcept {
    Lifetime::end(*state);
}

void LifetimeSource::restart() {
    end();
    state = std::make_shared<Lifetime::State>();
}

} // namespace haylen::core
