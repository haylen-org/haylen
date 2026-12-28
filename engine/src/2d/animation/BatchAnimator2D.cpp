#include "haylen/2d/animation/BatchAnimator2D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "core/IndexRemoval.hpp"
#include "haylen/core/JobSystem.hpp"

namespace haylen::animation2d {

void BatchAnimator2D::addAnimation(std::string name, SpriteAnimation2D animation) {
    if (name.empty() || animation.frames.empty()) {
        throw std::invalid_argument("An animation of an animated batch needs a name and at least one frame.");
    }

    animation.validate();

    if (!animations.empty() && animation.countsTicks() != ticks) {
        throw std::invalid_argument("The animations of an animated batch all count seconds or all count ticks.");
    }

    ticks = animation.countsTicks();

    const auto found = std::ranges::find(names, name);
    if (found != names.end()) {
        const auto slot = static_cast<std::size_t>(found - names.begin());
        animations[slot] = std::move(animation);
        for (std::size_t index = 0; index < states.size(); ++index) {
            if (states[index].animation == slot) {
                showTime(index);
            }
        }

        return;
    }

    names.push_back(std::move(name));
    animations.push_back(std::move(animation));
}

bool BatchAnimator2D::hasAnimation(std::string_view name) const noexcept {
    return std::ranges::find(names, name) != names.end();
}

std::vector<std::string> BatchAnimator2D::getAnimationNames() const {
    return names;
}

std::uint32_t BatchAnimator2D::findAnimation(std::string_view name) const {
    const auto found = std::ranges::find(names, name);
    if (found == names.end()) {
        throw std::invalid_argument("The animation \"" + std::string(name) + "\" does not exist in this animated batch.");
    }

    return static_cast<std::uint32_t>(found - names.begin());
}

void BatchAnimator2D::check(std::size_t index) const {
    if (index >= states.size()) {
        throw std::out_of_range("Animated batch index is out of range.");
    }
}

// A time that is no number would hold the sprite on one frame for good.
void BatchAnimator2D::requireFinite(double value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The speed and the time of a sprite of an animated batch are finite numbers.");
    }
}

std::size_t BatchAnimator2D::add(std::string_view animation, float speed) {
    const std::uint32_t slot = findAnimation(animation);
    requireFinite(speed);
    states.push_back({.animation = slot, .speed = speed});
    return states.size() - 1;
}

void BatchAnimator2D::remove(std::size_t index) {
    check(index);
    states.erase(states.begin() + static_cast<std::ptrdiff_t>(index));
    moveTargets(std::array{static_cast<std::uint32_t>(index)});
}

void BatchAnimator2D::remove(std::span<const std::uint32_t> indices) {
    core::IndexRemoval::check(indices, states.size());
    core::IndexRemoval::apply(states, indices);
    moveTargets(indices);
}

void BatchAnimator2D::moveTargets(std::span<const std::uint32_t> removed) noexcept {
    for (StateGraphTarget* target : targets) {
        target->leave(removed);
    }
}

void BatchAnimator2D::clear() noexcept {
    states.clear();
    endedMembers.clear();
    for (StateGraphTarget* target : targets) {
        target->gone = true;
    }
}

void BatchAnimator2D::reserve(std::size_t count) {
    states.reserve(count);
}

void BatchAnimator2D::play(std::size_t index, std::string_view animation, bool restart) {
    check(index);
    const std::uint32_t slot = findAnimation(animation);
    State& state = states[index];
    if (state.animation == slot && !restart) {
        return;
    }

    state = {.animation = slot, .speed = state.speed};
    reportFrame(index);
}

const std::string& BatchAnimator2D::getAnimation(std::size_t index) const {
    check(index);
    return names[states[index].animation];
}

std::size_t BatchAnimator2D::getFrame(std::size_t index) const {
    check(index);
    return states[index].frame;
}

double BatchAnimator2D::getTime(std::size_t index) const {
    check(index);
    return states[index].time;
}

const SpriteFrame2D& BatchAnimator2D::getShownFrame(std::size_t index) const {
    check(index);
    const State& state = states[index];
    return animations[state.animation].frames[state.frame];
}

void BatchAnimator2D::seek(std::size_t index, double value) {
    check(index);
    requireFinite(value);
    states[index].time = value;
    showTime(index);
}

void BatchAnimator2D::showTime(std::size_t index) {
    State& state = states[index];
    const SpriteAnimation2D& animation = animations[state.animation];
    state.frame = static_cast<std::uint32_t>(animation.frameAt(state.time));
    state.ended = state.ended && animation.loop == animation::Loop::Once && state.time >= animation.getDuration();
    reportFrame(index);
}

double BatchAnimator2D::getCycleDuration(std::size_t index) const {
    check(index);
    return animations[states[index].animation].getCycleDuration();
}

float BatchAnimator2D::getSpeed(std::size_t index) const {
    check(index);
    return states[index].speed;
}

void BatchAnimator2D::setSpeed(std::size_t index, float value) {
    check(index);
    requireFinite(value);
    states[index].speed = value;
}

void BatchAnimator2D::update(float deltaSeconds, core::JobSystem* jobs) {
    if (!canUpdate()) {
        throw std::logic_error("The animations of the animated batch count ticks, so it advances with \"step\".");
    }

    advance(deltaSeconds, jobs);
}

void BatchAnimator2D::step(std::uint32_t count, core::JobSystem* jobs) {
    if (!canStep()) {
        throw std::logic_error("The animations of the animated batch count seconds, so it cannot step by ticks.");
    }

    advance(static_cast<float>(count), jobs);
}

void BatchAnimator2D::advance(float amount, core::JobSystem* jobs) {
    // clang-format off
    const auto run = [this, amount](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            State& state = states[index];
            const SpriteAnimation2D& animation = animations[state.animation];
            state.time += static_cast<double>(amount * state.speed);
            state.justEnded = !state.ended && animation.loop == animation::Loop::Once && state.time >= animation.getDuration();
            state.ended = state.ended || state.justEnded;
            const auto shown = static_cast<std::uint32_t>(animation.frameAt(state.time));
            if (shown != state.frame) {
                state.frame = shown;
                reportFrame(index);
            }
        }
    };
    // clang-format on
    if (jobs != nullptr && states.size() >= kParallelMembers) {
        jobs->parallelFor(0, states.size(), kParallelGrain, run);
    } else {
        run(0, states.size());
    }

    endedMembers.clear();
    for (std::size_t index = 0; index < states.size(); ++index) {
        if (states[index].justEnded) {
            endedMembers.push_back(index);
        }
    }

    // A listener may update the batch again, which fills the list anew, so the listeners hear a copy of it.
    if (!endedMembers.empty()) {
        const std::vector<std::size_t> ended = endedMembers;
        completed.emit(ended);
    }
}

void BatchAnimator2D::reportFrame(std::size_t index) const {
    if (onFrame) {
        onFrame(index);
    }
}

bool BatchAnimator2D::isPlaying() const noexcept {
    return std::ranges::any_of(states, [](const State& state) { return !state.ended && state.speed != 0.0F; });
}

BatchAnimator2D::StateGraphTarget::StateGraphTarget(std::shared_ptr<BatchAnimator2D> target, std::size_t index) : animator(std::move(target)), member(index) {
    if (!animator || member >= animator->size()) {
        throw std::invalid_argument("A state graph player needs a sprite of its animated batch.");
    }

    animator->targets.push_back(this);
}

BatchAnimator2D::StateGraphTarget::~StateGraphTarget() {
    std::erase(animator->targets, this);
}

void BatchAnimator2D::StateGraphTarget::leave(std::span<const std::uint32_t> removed) noexcept {
    const auto place = std::ranges::lower_bound(removed, member);
    gone = gone || (place != removed.end() && *place == member);
    member -= static_cast<std::size_t>(place - removed.begin());
}

void BatchAnimator2D::StateGraphTarget::requireCharacter() const {
    if (gone) {
        throw std::logic_error("The sprite that the state graph plays on left its animated batch, so its player moves nothing. Let go of the player.");
    }
}

bool BatchAnimator2D::StateGraphTarget::hasClip(std::string_view name) const {
    return animator->hasAnimation(name);
}

bool BatchAnimator2D::StateGraphTarget::canBlend() const {
    return false;
}

float BatchAnimator2D::StateGraphTarget::getDuration(std::string_view clip) const {
    return static_cast<float>(animator->animations[animator->findAnimation(clip)].getCycleDuration());
}

double BatchAnimator2D::StateGraphTarget::getTime() const {
    return gone ? 0.0 : animator->getTime(member);
}

double BatchAnimator2D::StateGraphTarget::getElapsed() const {
    return gone ? 0.0 : animator->getTime(member);
}

float BatchAnimator2D::StateGraphTarget::getCycleDuration() const {
    return gone ? 0.0F : static_cast<float>(animator->getCycleDuration(member));
}

void BatchAnimator2D::StateGraphTarget::play(const std::string& clip, double share, const animation::StateGraph::Fade&) {
    if (gone) {
        return;
    }

    animator->play(member, clip, true);
    animator->seek(member, share * animator->getCycleDuration(member));
}

// A sprite of a batch shows one frame at a time, so a player refuses the trees of its graph before it hands any leaves.
void BatchAnimator2D::StateGraphTarget::blend(std::span<const animation::BlendTree::Leaf>, float) {
    throw std::logic_error("A sprite of an animated batch shows one frame at a time and blends no clips.");
}

} // namespace haylen::animation2d
