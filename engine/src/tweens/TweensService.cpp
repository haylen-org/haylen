#include "tweens/TweensService.hpp"

#include <cmath>
#include <format>
#include <functional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/ParentMode.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/tweens/TweenObject.hpp"
#include "tweens/ContractTrack.hpp"

namespace haylen::tweens {

// The callback and the parent are held before anything can fail, so a refused tween releases them too, and the slot of the tween holds the callback until the tween goes, which the frame thread does.
HaylenHandle TweensService::animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) {
    auto callback = std::make_shared<core::ContractCallback>(finished);
    std::function<core::ProcessMode()> parentMode = core::ParentMode::follow(options.parent);
    const core::TypeDescriptor& type = requireObject(object);
    std::shared_ptr<core::PropertyTween> tween = makeTween(type, object.pointer, property, options, std::move(parentMode));
    return run(tween, callback);
}

// The callback, the parent and the track belong to the tween from the start, so a refused tween releases them too.
HaylenHandle TweensService::animateTrack(TweenTrackClient track, HaylenCallback finished, const TweensClient::Options& options) {
    auto callback = std::make_shared<core::ContractCallback>(finished);
    std::function<core::ProcessMode()> parentMode = core::ParentMode::follow(options.parent);
    if (!track.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween of a track needs the track that writes its values.");
    }

    auto written = std::make_unique<ContractTrack>(track);
    if (options.target == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween of a track needs the owner of its target in \"target\", so it never writes into a target that is gone.");
    }

    if (!options.from.isNil() || !options.to.isNil() || !options.interpolator.empty() || !options.motion.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween of a track takes its values from the track, so \"from\", \"to\", \"interpolator\" and \"motion\" stay empty.");
    }

    written->setTarget(lifetimes->toLifetime(options.target));
    try {
        auto tween = std::make_shared<core::PropertyTween>(options.duration);
        tween->addTrack(std::move(written));
        configure(*tween, options, std::move(parentMode));
        return run(tween, callback);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

HaylenHandle TweensService::run(const std::shared_ptr<core::PropertyTween>& tween, const std::shared_ptr<core::ContractCallback>& callback) {
    // The handle that `keep` gives the tween once the manager took it.
    const HaylenHandle id = next;
    if (callback->isPresent()) {
        // clang-format off
        tween->finished.connect([callback, id](bool completed) {
            const HaylenTweensTweensFinished arguments = TweensClient::Finished::toC({.tween = id, .completed = completed, .next = nullptr});
            callback->invoke(arguments.header);
        });
        // clang-format on
    }

    tweens.add(tween);
    return keep(tween, tween);
}

void TweensService::cancel(HaylenHandle tween) {
    find(tween)->cancel();
}

void TweensService::complete(HaylenHandle tween) {
    find(tween)->complete();
}

void TweensService::pause(HaylenHandle tween) {
    find(tween)->pause();
}

void TweensService::resume(HaylenHandle tween) {
    find(tween)->resume();
}

void TweensService::restart(HaylenHandle tween) {
    find(tween)->restart();
}

void TweensService::reverse(HaylenHandle tween) {
    find(tween)->reverse();
}

void TweensService::seek(HaylenHandle tween, float seconds) {
    const std::shared_ptr<core::Tween> moved = find(tween);
    try {
        moved->seek(seconds);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void TweensService::setProgress(HaylenHandle tween, float progress) {
    const std::shared_ptr<core::Tween> moved = find(tween);
    try {
        moved->setProgress(progress);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void TweensService::setTweenTimeScale(HaylenHandle tween, float scale) {
    const std::shared_ptr<core::Tween> scaled = find(tween);
    try {
        scaled->setTimeScale(scale);
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

TweensClient::State TweensService::getState(HaylenHandle tween) {
    const std::shared_ptr<core::Tween> playing = find(tween);
    return {.time = playing->getTime(), .progress = playing->getProgress(), .duration = playing->getDuration(), .timeScale = playing->getTimeScale(), .paused = playing->isPaused(), .reversed = playing->isReversed(), .next = nullptr};
}

void TweensService::cancelTag(std::string_view tag) {
    tweens.cancelTag(tag);
}

// The service of the engine plays the tweens that the engine made as they are, and a tween of another implementation animates through `animate`.
HaylenHandle TweensService::play(TweenClient tween) {
    const TweenObject* lent = TweenObject::find(tween);
    const std::shared_ptr<core::Tween> played = lent != nullptr ? lent->getTween() : nullptr;
    const std::shared_ptr<core::PropertyTween> property = lent != nullptr ? lent->getPropertyTween() : nullptr;
    tween.release();
    if (!played) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The tweens of the engine play only the tweens that the engine made, so a plugin animates the properties of its objects with \"animate\".");
    }

    tweens.add(played);
    return keep(played, property);
}

void TweensService::overwrite(HaylenHandle tween) {
    const std::shared_ptr<core::Tween> playing = find(tween);
    const std::shared_ptr<core::PropertyTween> property = started.at(tween).property.lock();
    if (!property) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::format("The tween {} animates no properties of its own, so no other tween gives any up to it.", tween));
    }

    tweens.overwrite(*property);
}

void TweensService::completeTag(std::string_view tag, const TweensClient::Completion& options) {
    tweens.completeTag(tag, options.withCallbacks);
}

void TweensService::pauseTag(std::string_view tag) {
    tweens.pauseTag(tag, true);
}

void TweensService::resumeTag(std::string_view tag) {
    tweens.pauseTag(tag, false);
}

void TweensService::cancelAll() {
    tweens.cancelAll();
}

void TweensService::setTimeScale(std::string_view tag, float scale) {
    if (!std::isfinite(scale) || scale < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The time scale of a tag must be a finite number of 0 or more.");
    }

    tweens.setTimeScale(tag, scale);
}

float TweensService::getTimeScale(std::string_view tag) noexcept {
    return tweens.getTimeScale(tag);
}

std::uint32_t TweensService::getCount() noexcept {
    return static_cast<std::uint32_t>(tweens.size());
}

void TweensService::forgetEnded() {
    std::erase_if(started, [](const auto& entry) { return entry.second.tween.expired() || !entry.second.tween.lock()->isAlive(); });
}

HaylenHandle TweensService::keep(const std::shared_ptr<core::Tween>& tween, const std::shared_ptr<core::PropertyTween>& property) {
    const HaylenHandle id = next++;
    started.emplace(id, Played{.tween = tween, .property = property});
    return id;
}

const core::TypeDescriptor& TweensService::requireObject(HaylenInstance object) const {
    if (object.pointer == nullptr || object.type >= types->size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween needs an object of a registered type.");
    }

    const core::TypeDescriptor& type = types->at(object.type);
    if (!type.isValid(object.pointer)) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The object of the type \"{}\" is no longer usable.", type.getName()));
    }

    return type;
}

// The interpolator and the motion of the options shape the value, and an unknown name throws `std::invalid_argument`, which the caller refuses with its sentence.
core::TweenProperty TweensService::toProperty(const TweensClient::Options& options) const {
    const bool hasStart = !options.from.isNil();
    const bool hasEnd = !options.to.isNil();
    if (!hasStart && !hasEnd) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween needs a value in \"from\", in \"to\" or in both.");
    }

    core::TweenProperty value = hasStart && hasEnd ? core::TweenProperty::fromTo(options.from, options.to) : hasStart ? core::TweenProperty::from(options.from) : core::TweenProperty::to(options.to);
    if (!options.interpolator.empty()) {
        value.setInterpolator(interpolators.resolve(options.interpolator));
    }

    if (!options.motion.empty()) {
        value.setMotion(motions.make(options.motion, options.motionParameters));
    }

    return value;
}

// The owner of the object ends the tween before it writes into an object that is gone, so a tween without one is refused.
std::shared_ptr<core::PropertyTween> TweensService::makeTween(const core::TypeDescriptor& type, void* object, std::string_view property, const TweensClient::Options& options, std::function<core::ProcessMode()> parentMode) const {
    if (options.target == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween needs the owner of its object in \"target\", so it never writes into an object that is gone.");
    }

    const core::Lifetime target = lifetimes->toLifetime(options.target);
    try {
        core::TweenProperty value = toProperty(options);
        const bool showsStart = value.getMode() == core::TweenProperty::Mode::From;
        auto tween = std::make_shared<core::PropertyTween>(options.duration);
        tween->addTrack(core::PropertyTrack::forProperty(type, object, property, target, std::move(value)));
        configure(*tween, options, std::move(parentMode));

        // A `from` tween shows its start value right away, even while its delay runs.
        if (showsStart) {
            tween->renderStart();
        }

        return tween;
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void TweensService::configure(core::PropertyTween& tween, const TweensClient::Options& options, std::function<core::ProcessMode()> parentMode) const {
    tween.setEase(easings.resolve(options.ease));
    tween.setDelay(options.delay);
    tween.setRepeatCount(options.repeatCount);
    tween.setRepeatDelay(options.repeatDelay);
    tween.setLoopMode(options.loopMode);
    tween.setProcessMode(options.processMode);
    tween.setParentMode(std::move(parentMode));
    tween.setTimeSource(options.unscaled ? core::Tween::TimeSource::Unscaled : core::Tween::TimeSource::Scaled);
    tween.setTag(std::string(options.tag));
    tween.setOwner(lifetimes->toLifetime(options.owner));
}

// The tween is held while the call acts on it, since a tween that is cancelled may leave the manager inside the call.
std::shared_ptr<core::Tween> TweensService::find(HaylenHandle tween) const {
    const auto found = started.find(tween);
    const std::shared_ptr<core::Tween> playing = found != started.end() ? found->second.tween.lock() : nullptr;
    if (!playing || !playing->isAlive()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The tween {} ended or was never started.", tween));
    }

    return playing;
}

} // namespace haylen::tweens
