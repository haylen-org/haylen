#include "haylen/2d/animation/Animator.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

namespace haylen::animation2d {

void Animator::add(std::string name, Animation animation) {
    if (name.empty() || animation.frames.empty() || !animation.texture.isValid()) {
        throw std::invalid_argument("An animation needs a name, a texture and at least one frame.");
    }

    animation.validate();

    // Replacing the animation that plays keeps its time, so its frame is looked up again among the new frames, and a step that a callback of the old frames runs in stops there.
    if (name == current) {
        frame = animation.frameAt(time);
        ++plays;
    }

    animations.insert_or_assign(std::move(name), std::move(animation));
}

bool Animator::has(std::string_view name) const {
    return animations.contains(name);
}

const Animation& Animator::getAnimation(std::string_view name) const {
    const auto found = animations.find(name);
    if (found == animations.end()) {
        throw std::invalid_argument("The animation \"" + std::string(name) + "\" does not exist in this animator.");
    }

    return found->second;
}

void Animator::play(std::string_view name, bool restart) {
    (void)getAnimation(name);
    pending.clear();

    if (current == name && !restart) {
        playing = true;
        return;
    }

    current = std::string(name);
    time = 0.0F;
    frame = 0;
    ++plays;
    playing = true;
    entered = false;
    completeReported = false;
}

void Animator::queue(std::string_view name) {
    (void)getAnimation(name);

    if (current.empty() || isFinished()) {
        play(name, true);
        return;
    }

    pending.emplace_back(name);
}

void Animator::seek(float value) {
    if (current.empty()) {
        return;
    }

    if (!std::isfinite(value)) {
        throw std::invalid_argument("An animator seeks only to a finite time.");
    }

    time = value;
    frame = getAnimation(current).frameAt(time);
}

void Animator::stop() noexcept {
    playing = false;
}

void Animator::update(float deltaSeconds) {
    if (!playing || current.empty()) {
        return;
    }

    const Animation& active = getAnimation(current);
    if (active.countsTicks()) {
        throw std::logic_error("The animation \"" + current + "\" counts ticks, so it advances with \"step\".");
    }

    advance(active, deltaSeconds);
}

void Animator::step(std::uint32_t ticks) {
    if (!playing || current.empty()) {
        return;
    }

    const Animation& active = getAnimation(current);
    if (!active.countsTicks()) {
        throw std::logic_error("The animation \"" + current + "\" counts seconds, so it cannot step by ticks.");
    }

    advance(active, static_cast<float>(ticks));
}

// Shows a frame, reports it and runs its events, unless a callback already switched or replaced the animation.
void Animator::enter(std::size_t shown) {
    frame = shown;
    const std::string name = current;
    const std::uint64_t played = plays;

    if (onFrame) {
        onFrame(name, frame);
    }

    if (plays != played) {
        return;
    }

    const std::vector<std::string> events = getAnimation(name).frames[shown].events;
    for (std::size_t index = 0; index < events.size() && onEvent && plays == played; ++index) {
        onEvent(name, events[index], shown);
    }
}

void Animator::advance(const Animation& active, float amount) {
    const std::uint64_t played = plays;
    if (!entered) {
        entered = true;
        const std::vector<std::string> events = active.frames[frame].events;
        for (std::size_t index = 0; index < events.size() && onEvent; ++index) {
            onEvent(current, events[index], frame);

            if (plays != played) {
                return;
            }
        }
    }

    const float previous = time;
    const float next = time + amount * speed;
    if (!std::isfinite(next)) {
        throw std::invalid_argument("An animator advances only to a finite time, so its speed and its steps are finite numbers.");
    }

    time = next;
    const float cycle = active.getCycleDuration();
    if (time < previous) {
        const std::size_t shown = active.frameAt(time);
        if (shown != frame) {
            enter(shown);
        }
    } else {
        // Every change of frame between the two times is entered in order, and a step of a looping animation longer than a few passes keeps only its last ones.
        const bool repeats = active.loop != Animation::Loop::Once && cycle > 0.0F;
        const float cursor = repeats && time - previous > cycle * kMaxPasses ? time - cycle * kMaxPasses : previous;
        for (Animation::Change change = active.getNextChange(cursor); change.time <= time && plays == played; change = active.getNextChange(change.time)) {
            if (change.frame != frame) {
                enter(change.frame);
            }
        }
    }

    if (plays != played) {
        return;
    }

    if (isFinished() && !completeReported) {
        completeReported = true;
        playing = false;

        if (onComplete) {
            onComplete(current);
        }
    }

    // The next queued animation takes over when the time crosses the end of a pass, unless a callback already switched animations.
    const bool passEnded = cycle <= 0.0F || std::floor(time / cycle) > std::floor(previous / cycle);
    if (!pending.empty() && passEnded && plays == played) {
        std::deque<std::string> rest = std::move(pending);
        const std::string queued = std::move(rest.front());
        rest.pop_front();
        play(queued, true);
        pending = std::move(rest);
    }
}

const SpriteFrame* Animator::getShownFrame() const {
    return current.empty() ? nullptr : &getAnimation(current).frames[frame];
}

bool Animator::isFinished() const noexcept {
    if (current.empty()) {
        return false;
    }

    const Animation& active = animations.find(current)->second;
    return active.loop == Animation::Loop::Once && time >= active.getDuration();
}

} // namespace haylen::animation2d
