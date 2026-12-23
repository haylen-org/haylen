#include "haylen/ai/PerceptionClock.hpp"

#include <algorithm>

#include "haylen/ai/Perception.hpp"

namespace haylen::ai {

PerceptionClock::~PerceptionClock() {
    end();
}

void PerceptionClock::follow(const std::shared_ptr<Perception>& perception) {
    const bool known = std::ranges::any_of(followed, [&perception](const std::weak_ptr<Perception>& each) { return each.lock() == perception; });
    if (!known) {
        followed.push_back(perception);
    }
}

void PerceptionClock::advance(float deltaSeconds) {
    updated.clear();
    std::erase_if(followed, [](const std::weak_ptr<Perception>& each) { return each.expired(); });
    for (const std::weak_ptr<Perception>& each : followed) {
        const std::shared_ptr<Perception> perception = each.lock();
        if (perception->takeClock(lifetime.getLifetime())) {
            perception->update(deltaSeconds);
            updated.push_back(perception.get());
        }
    }
}

void PerceptionClock::shiftOrigin(const math::DVec3& offset) {
    for (const std::weak_ptr<Perception>& each : followed) {
        const std::shared_ptr<Perception> perception = each.lock();
        if (perception != nullptr && perception->takeClock(lifetime.getLifetime())) {
            perception->shiftOrigin(offset);
        }
    }
}

// An update without time loses every target that nothing saw since the update before.
void PerceptionClock::end() {
    if (lifetime.isEnded()) {
        return;
    }

    advance(0.0F);
    followed.clear();
    lifetime.end();
}

} // namespace haylen::ai
