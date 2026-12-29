#include "nodes/PointerClock.hpp"

#include <exception>
#include <utility>

#include "haylen/core/FailureList.hpp"

namespace haylen::nodes {

void PointerClock::add(const std::shared_ptr<Follower>& follower) {
    std::erase_if(followers, [](const std::weak_ptr<Follower>& entry) { return entry.expired(); });
    followers.push_back(follower);
}

void PointerClock::beginFrame(double elapsed, const input::GestureRecognizer::Settings& gestures, float slopPoints, float pixels) {
    ++frame;
    seconds += elapsed;
    longPressDuration = gestures.longPressDuration.value_or(input::PressTimes::kLongPress);
    pressSeries = gestures.getPressSeries();
    slop = slopPoints;
    pixelsPerPoint = pixels;
    telling.clear();
    for (const std::weak_ptr<Follower>& entry : followers) {
        if (std::shared_ptr<Follower> follower = entry.lock()) {
            telling.push_back(std::move(follower));
        }
    }

    core::FailureList failures;
    for (const std::shared_ptr<Follower>& follower : telling) {
        try {
            follower->update();
        } catch (const std::exception&) {
            failures.add(std::current_exception());
        }
    }

    telling.clear();
    failures.raise();
}

} // namespace haylen::nodes
