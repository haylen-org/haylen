#include "haylen/core/TweenManager.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/PropertyTween.hpp"

namespace haylen::core {

TweenManager::~TweenManager() {
    clear();
}

std::size_t TweenManager::getGroup(std::string_view tag) {
    const auto found = std::find_if(groups.begin(), groups.end(), [tag](const Group& group) { return !group.free && group.tag == tag; });
    if (found != groups.end()) {
        return static_cast<std::size_t>(found - groups.begin());
    }

    const auto unused = std::find_if(groups.begin(), groups.end(), [](const Group& group) { return group.free; });
    if (unused != groups.end()) {
        *unused = {.tag = std::string(tag)};
        return static_cast<std::size_t>(unused - groups.begin());
    }

    groups.push_back({.tag = std::string(tag)});
    return groups.size() - 1;
}

bool TweenManager::isManaged(const Tween& tween) const noexcept {
    return tween.isActive() && tween.manager == this;
}

void TweenManager::add(std::shared_ptr<Tween> tween) {
    if (!tween) {
        throw std::invalid_argument("The tween manager cannot play an empty tween.");
    }

    if (closed) {
        throw std::logic_error("The app stopped, so it plays no more tweens.");
    }

    if (!tween->isActive() || tween->manager != nullptr || tween->isInTimeline()) {
        throw std::logic_error("A tween plays in one manager or timeline at a time, and a cancelled tween cannot play again.");
    }

    tween->manager = this;
    tween->group = getGroup(tween->getTag());

    // Tweens added from a callback wait for the next update so the running iteration stays valid.
    (updating ? pending : tweens).push_back(std::move(tween));
}

// A tween joins a timeline right after it started most of the time, so the search begins at the newest one.
void TweenManager::detach(Tween& tween) {
    tween.manager = nullptr;

    if (updating) {
        return;
    }

    const auto found = std::find_if(tweens.rbegin(), tweens.rend(), [&tween](const std::shared_ptr<Tween>& candidate) { return candidate.get() == &tween; });
    if (found != tweens.rend()) {
        tweens.erase(std::next(found).base());
    }
}

void TweenManager::advanceAll(const FrameClock& clock, bool fixed) {
    updating = true;

    try {
        const std::size_t count = tweens.size();
        for (std::size_t index = 0; index < count; ++index) {
            Tween& tween = *tweens[index];
            if (tween.manager == this && tween.isActive() && tween.getOwner().isEnded()) {
                tween.cancel();
                continue;
            }

            if (tween.manager != this || !tween.isPlaying() || (tween.getTimeSource() == Tween::TimeSource::FixedStep) != fixed || !clock.canProcess(tween.resolveProcessMode())) {
                continue;
            }

            const double delta = fixed ? clock.getFixedStep() : (tween.getTimeSource() == Tween::TimeSource::Unscaled ? clock.getUnscaledDelta() : clock.getDelta());
            double step = delta * static_cast<double>(groups[tween.group].timeScale);

            // A tween that skips under reduced motion completes at once, and one that never ends holds still.
            if (reducedMotion && tween.getMotionReduction() == MotionReduction::Skip) {
                tween.complete();
                continue;
            }

            if (reducedMotion && tween.getMotionReduction() == MotionReduction::Shorten) {
                step *= static_cast<double>(kShortenedSpeed);
            }

            tween.advance(std::exchange(tween.held, false) ? 0.0 : step);
        }
    } catch (...) {
        finishUpdate();
        throw;
    }

    finishUpdate();
}

bool TweenManager::isAnimating(const FrameClock& clock) const {
    for (const auto* list : {&tweens, &pending}) {
        for (const std::shared_ptr<Tween>& tween : *list) {
            if (tween->manager == this && tween->isPlaying() && clock.canProcess(tween->resolveProcessMode())) {
                return true;
            }
        }
    }

    return false;
}

void TweenManager::update(const FrameClock& clock) {
    advanceAll(clock, false);
}

void TweenManager::holdNew() noexcept {
    for (const auto* list : {&tweens, &pending}) {
        for (const std::shared_ptr<Tween>& tween : *list) {
            tween->held = !tween->stepped && tween->getTimeSource() != Tween::TimeSource::FixedStep;
        }
    }
}

void TweenManager::fixedUpdate(const FrameClock& clock) {
    advanceAll(clock, true);
}

void TweenManager::finishUpdate() {
    updating = false;
    std::erase_if(tweens, [this](const std::shared_ptr<Tween>& tween) { return !tween->isActive() || tween->manager != this; });
    std::move(pending.begin(), pending.end(), std::back_inserter(tweens));
    pending.clear();
    releaseUnusedGroups();
}

// The group of tweens without a tag stays first, and the free groups at the end leave the list.
void TweenManager::releaseUnusedGroups() noexcept {
    for (Group& group : groups) {
        group.users = 0;
    }

    for (const std::shared_ptr<Tween>& tween : tweens) {
        ++groups[tween->group].users;
    }

    for (std::size_t index = 1; index < groups.size(); ++index) {
        Group& group = groups[index];
        group.free = group.users == 0 && group.timeScale == 1.0F;
    }

    while (groups.size() > 1 && groups.back().free) {
        groups.pop_back();
    }
}

void TweenManager::overwrite(const PropertyTween& tween) {
    for (const auto* list : {&tweens, &pending}) {
        const std::vector<std::shared_ptr<Tween>> snapshot = *list;
        for (const std::shared_ptr<Tween>& candidate : snapshot) {
            if (candidate->isActive()) {
                candidate->yieldTo(tween);
            }
        }
    }
}

void TweenManager::cancelTarget(const Lifetime& target) {
    for (const auto* list : {&tweens, &pending}) {
        const std::vector<std::shared_ptr<Tween>> snapshot = *list;
        for (const std::shared_ptr<Tween>& candidate : snapshot) {
            if (candidate->isActive()) {
                static_cast<void>(candidate->cancelTarget(target));
            }
        }
    }
}

std::vector<std::shared_ptr<Tween>> TweenManager::collectTagged(std::string_view tag) const {
    std::vector<std::shared_ptr<Tween>> tagged;
    for (const auto* list : {&tweens, &pending}) {
        std::copy_if(list->begin(), list->end(), std::back_inserter(tagged), [tag, this](const std::shared_ptr<Tween>& tween) { return isManaged(*tween) && tween->getTag() == tag; });
    }

    return tagged;
}

void TweenManager::cancelTag(std::string_view tag) {
    for (const std::shared_ptr<Tween>& tween : collectTagged(tag)) {
        tween->cancel();
    }
}

void TweenManager::completeTag(std::string_view tag, const Tween::Completion& completion) {
    for (const std::shared_ptr<Tween>& tween : collectTagged(tag)) {
        tween->complete(completion);
    }
}

void TweenManager::pauseTag(std::string_view tag, bool paused) {
    for (const std::shared_ptr<Tween>& tween : collectTagged(tag)) {
        if (paused) {
            tween->pause();
        } else {
            tween->resume();
        }
    }
}

void TweenManager::setTagTimeScale(std::string_view tag, float value) {
    if (!(value >= 0.0F && std::isfinite(value))) {
        throw std::invalid_argument("A tween time scale must be a finite number of 0 or more.");
    }

    groups[getGroup(tag)].timeScale = value;
}

float TweenManager::getTagTimeScale(std::string_view tag) const noexcept {
    const auto found = std::find_if(groups.begin(), groups.end(), [tag](const Group& group) { return group.tag == tag; });
    return found != groups.end() ? found->timeScale : 1.0F;
}

void TweenManager::cancelAll() {
    std::vector<std::shared_ptr<Tween>> all;
    for (const auto* list : {&tweens, &pending}) {
        std::copy_if(list->begin(), list->end(), std::back_inserter(all), [this](const std::shared_ptr<Tween>& tween) { return isManaged(*tween); });
    }

    for (const std::shared_ptr<Tween>& tween : all) {
        tween->cancel();
    }
}

void TweenManager::clear() noexcept {
    for (auto* list : {&tweens, &pending}) {
        for (const std::shared_ptr<Tween>& tween : *list) {
            if (tween->manager == this) {
                tween->discard();
            }
        }
    }

    pending.clear();

    if (!updating) {
        tweens.clear();
    }
}

void TweenManager::close() noexcept {
    clear();
    closed = true;
}

std::size_t TweenManager::size() const noexcept {
    std::size_t count = 0;
    for (const auto* list : {&tweens, &pending}) {
        count += static_cast<std::size_t>(std::count_if(list->begin(), list->end(), [this](const std::shared_ptr<Tween>& tween) { return isManaged(*tween); }));
    }

    return count;
}

} // namespace haylen::core
