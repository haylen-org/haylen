#pragma once

#include <memory>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/DVec3.hpp"

namespace haylen::ai {

class Perception;

// Runs the clocks of the perceptions that the senses of one physics world, of either dimension, publish into. It follows a perception from its first sense for as long as somebody else holds it, so a perception keeps its time, loses the targets in view and forgets them after its last sense ended too. A perception that several clocks follow runs on the first of them, and on the next one once that clock ended, so its time never passes twice.
class PerceptionClock final {
  public:
    PerceptionClock() = default;
    ~PerceptionClock();

    PerceptionClock(const PerceptionClock&) = delete;
    PerceptionClock& operator=(const PerceptionClock&) = delete;

    // Following a perception twice does nothing.
    void follow(const std::shared_ptr<Perception>& perception);

    // Updates every perception that runs on the clock by the time, as `Perception::update` does.
    void advance(float deltaSeconds);

    // Moves the places that the perceptions on the clock remember, as `Perception::shiftOrigin` does.
    void shiftOrigin(const math::DVec3& offset);

    // Loses the targets that sight still sees in the perceptions on the clock, since their senses ended with it, and lets the perceptions go. Ending an ended clock does nothing.
    void end();

    // The perceptions that the last call of `advance` or `end` updated, each once.
    [[nodiscard]] const std::vector<Perception*>& getUpdated() const noexcept {
        return updated;
    }

  private:
    std::vector<std::weak_ptr<Perception>> followed;
    std::vector<Perception*> updated;
    core::LifetimeSource lifetime;
};

} // namespace haylen::ai
