#include "tweens/TweensService.hpp"

#include <cmath>
#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::tweens {

// The callback is held before anything can fail, so a refused tween releases it too, and the slot of the tween holds it until the tween goes, which the frame thread does.
HaylenHandle TweensService::animate(HaylenInstance object, std::string_view property, HaylenCallback finished, const TweensClient::Options& options) {
    auto callback = std::make_shared<core::ContractCallback>(finished);
    const core::TypeDescriptor& type = requireObject(object);
    std::shared_ptr<core::PropertyTween> tween = makeTween(type, object.pointer, property, options);

    const HaylenHandle id = next++;
    if (callback->isPresent()) {
        // clang-format off
        tween->finished.connect([callback, id](bool completed) {
            const HaylenTweensTweensFinished arguments = TweensClient::Finished::toC({.tween = id, .completed = completed, .next = nullptr});
            callback->invoke(arguments.header);
        });
        // clang-format on
    }

    tweens.add(tween);
    started.emplace(id, tween);
    return id;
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

void TweensService::cancelTag(std::string_view tag) {
    tweens.cancelTag(tag);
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
    std::erase_if(started, [](const auto& entry) { return entry.second.expired() || !entry.second.lock()->isAlive(); });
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

core::TweenProperty TweensService::toProperty(const TweensClient::Options& options) {
    const bool hasStart = !options.from.isNil();
    const bool hasEnd = !options.to.isNil();
    if (hasStart && hasEnd) {
        return core::TweenProperty::fromTo(options.from, options.to);
    }

    if (hasStart) {
        return core::TweenProperty::from(options.from);
    }

    if (hasEnd) {
        return core::TweenProperty::to(options.to);
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween needs a value in \"from\", in \"to\" or in both.");
}

// The owner of the object ends the tween before it writes into an object that is gone, so a tween without one is refused.
std::shared_ptr<core::PropertyTween> TweensService::makeTween(const core::TypeDescriptor& type, void* object, std::string_view property, const TweensClient::Options& options) const {
    if (options.target == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A tween needs the owner of its object in \"target\", so it never writes into an object that is gone.");
    }

    const core::Lifetime target = lifetimes->toLifetime(options.target);
    const core::Lifetime owner = lifetimes->toLifetime(options.owner);
    core::TweenProperty value = toProperty(options);
    const bool showsStart = value.getMode() == core::TweenProperty::Mode::From;
    try {
        auto tween = std::make_shared<core::PropertyTween>(options.duration);
        tween->addTrack(core::PropertyTrack::forProperty(type, object, property, target, std::move(value)));
        tween->setEase(easings.resolve(options.ease));
        tween->setDelay(options.delay);
        tween->setRepeatCount(options.repeatCount);
        tween->setLoopMode(options.loopMode);
        tween->setProcessMode(options.processMode);
        tween->setTimeSource(options.unscaled ? core::Tween::TimeSource::Unscaled : core::Tween::TimeSource::Scaled);
        tween->setTag(std::string(options.tag));
        tween->setOwner(owner);

        // A `from` tween shows its start value right away, even while its delay runs.
        if (showsStart) {
            tween->renderStart();
        }

        return tween;
    } catch (const std::invalid_argument& failure) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

// The tween is held while the call acts on it, since a tween that is cancelled may leave the manager inside the call.
std::shared_ptr<core::Tween> TweensService::find(HaylenHandle tween) const {
    const auto found = started.find(tween);
    const std::shared_ptr<core::Tween> playing = found != started.end() ? found->second.lock() : nullptr;
    if (!playing || !playing->isAlive()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The tween {} ended or was never started.", tween));
    }

    return playing;
}

} // namespace haylen::tweens
