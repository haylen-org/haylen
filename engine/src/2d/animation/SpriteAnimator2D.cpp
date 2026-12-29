#include "haylen/2d/animation/SpriteAnimator2D.hpp"

#include <cmath>
#include <stdexcept>
#include <utility>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"

namespace haylen::animation2d {

void SpriteAnimator2D::describe(core::TypeBuilder<SpriteAnimator2D>& type) {
    type.name("SpriteAnimator2D");
}

void SpriteAnimator2D::add(std::string name, SpriteAnimation2D animation) {
    if (name.empty() || animation.frames.empty() || !animation.texture.isValid()) {
        throw std::invalid_argument("An animation needs a name, a texture and at least one frame.");
    }

    animation.validate();

    // Replacing the animation that plays keeps its time, so its frame is looked up again among the new frames, and a step that a listener of the old frames runs in stops there.
    if (name == current) {
        frame = animation.frameAt(time);
        ++plays;
    }

    animations.insert_or_assign(std::move(name), std::move(animation));
    completeReported = completeReported && isFinished();
}

bool SpriteAnimator2D::has(std::string_view name) const {
    return animations.contains(name);
}

const SpriteAnimation2D& SpriteAnimator2D::getAnimation(std::string_view name) const {
    const auto found = animations.find(name);
    if (found == animations.end()) {
        throw std::invalid_argument("The animation \"" + std::string(name) + "\" does not exist in this animator.");
    }

    return found->second;
}

void SpriteAnimator2D::play(std::string_view name, bool restart) {
    static_cast<void>(getAnimation(name));
    pending.clear();

    if (current == name && !restart) {
        return;
    }

    current = std::string(name);
    time = 0.0;
    frame = 0;
    ++plays;
    entered = false;
    completeReported = false;
}

void SpriteAnimator2D::queue(std::string_view name) {
    static_cast<void>(getAnimation(name));

    if (current.empty() || isFinished()) {
        play(name, true);
        return;
    }

    pending.emplace_back(name);
}

void SpriteAnimator2D::setTime(double value) {
    if (current.empty()) {
        return;
    }

    if (!std::isfinite(value)) {
        throw std::invalid_argument("The time of a sprite animator is a finite number.");
    }

    time = value;
    frame = getAnimation(current).frameAt(time);
    completeReported = completeReported && isFinished();
}

bool SpriteAnimator2D::isPlaying() const noexcept {
    return !paused && !current.empty() && !(completeReported && isFinished());
}

void SpriteAnimator2D::update(float deltaSeconds) {
    if (!isPlaying()) {
        return;
    }

    const SpriteAnimation2D& active = getAnimation(current);
    if (active.countsTicks()) {
        throw std::logic_error("The animation \"" + current + "\" counts ticks, so it advances with \"step\".");
    }

    advance(active, deltaSeconds);
}

void SpriteAnimator2D::step(std::uint32_t ticks) {
    if (!isPlaying()) {
        return;
    }

    const SpriteAnimation2D& active = getAnimation(current);
    if (!active.countsTicks()) {
        throw std::logic_error("The animation \"" + current + "\" counts seconds, so it cannot step by ticks.");
    }

    advance(active, static_cast<float>(ticks));
}

// Shows a frame, reports it and emits its events, unless a listener already switched or replaced the animation.
void SpriteAnimator2D::enter(std::size_t shown) {
    frame = shown;
    const std::string name = current;
    const std::uint64_t played = plays;
    frameEntered.emit({.animation = name, .time = time, .frame = frame});
    if (plays != played) {
        return;
    }

    const std::vector<std::string> events = getAnimation(name).frames[shown].events;
    for (std::size_t index = 0; index < events.size() && plays == played; ++index) {
        eventFired.emit({.animation = name, .event = events[index], .time = time, .frame = shown});
    }
}

void SpriteAnimator2D::advance(const SpriteAnimation2D& active, float amount) {
    const std::uint64_t played = plays;
    if (!entered) {
        entered = true;
        const std::string name = current;
        const std::vector<std::string> events = active.frames[frame].events;
        for (std::size_t index = 0; index < events.size(); ++index) {
            eventFired.emit({.animation = name, .event = events[index], .time = time, .frame = frame});

            if (plays != played) {
                return;
            }
        }
    }

    const double previous = time;
    const double next = time + static_cast<double>(amount * speed);
    if (!std::isfinite(next)) {
        throw std::invalid_argument("An animator advances only to a finite time, so its speed and its steps are finite numbers.");
    }

    time = next;
    const double cycle = active.getCycleDuration();
    if (time < previous) {
        const std::size_t shown = active.frameAt(time);
        if (shown != frame) {
            enter(shown);
        }
    } else {
        // Every change of frame between the two times is entered in order, and a step of a looping animation longer than a few passes keeps only its last ones.
        const bool repeats = active.loop != animation::Loop::Once && cycle > 0.0;
        const double cursor = repeats && time - previous > cycle * kMaxPasses ? time - cycle * kMaxPasses : previous;
        for (SpriteAnimation2D::Change change = active.getNextChange(cursor); change.time <= time && plays == played; change = active.getNextChange(change.time)) {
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

        // A listener that plays another animation still reads the name of the one that ended.
        const std::string name = current;
        completed.emit({.animation = name, .time = time, .frame = frame});
    }

    // The next queued animation takes over when the time crosses the end of a pass, unless a listener already switched animations.
    const bool passEnded = cycle <= 0.0 || std::floor(time / cycle) > std::floor(previous / cycle);
    if (!pending.empty() && passEnded && plays == played) {
        std::deque<std::string> rest = std::move(pending);
        const std::string queued = std::move(rest.front());
        rest.pop_front();
        play(queued, true);
        pending = std::move(rest);
    }
}

const SpriteFrame2D* SpriteAnimator2D::getShownFrame() const {
    return current.empty() ? nullptr : &getAnimation(current).frames[frame];
}

bool SpriteAnimator2D::isFinished() const noexcept {
    if (current.empty()) {
        return false;
    }

    const SpriteAnimation2D& active = animations.find(current)->second;
    return active.loop == animation::Loop::Once && time >= active.getDuration();
}

bool SpriteAnimator2D::StateGraphTarget::hasClip(std::string_view name) const {
    return animator->has(name);
}

bool SpriteAnimator2D::StateGraphTarget::canBlend() const {
    return false;
}

float SpriteAnimator2D::StateGraphTarget::getDuration(std::string_view clip) const {
    return static_cast<float>(animator->getAnimation(clip).getCycleDuration());
}

double SpriteAnimator2D::StateGraphTarget::getTime() const {
    return animator->getTime();
}

// The time of a sprite animator keeps growing past the ends of its animation, which shows the frame of the time in its pass.
double SpriteAnimator2D::StateGraphTarget::getElapsed() const {
    return animator->getTime();
}

float SpriteAnimator2D::StateGraphTarget::getCycleDuration() const {
    return static_cast<float>(animator->getAnimation(animator->getCurrent()).getCycleDuration());
}

void SpriteAnimator2D::StateGraphTarget::play(const std::string& clip, double share, const animation::StateGraph::Fade&) {
    animator->play(clip, true);
    animator->setTime(share * animator->getAnimation(clip).getCycleDuration());
}

// A sprite shows one frame at a time, so a player refuses the trees of its graph before it hands any leaves.
void SpriteAnimator2D::StateGraphTarget::blend(std::span<const animation::BlendTree::Leaf>, float) {
    throw std::logic_error("A sprite animator shows one frame at a time and blends no clips.");
}

} // namespace haylen::animation2d
