#include "haylen/tweens/TweenObject.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/Tween.hpp"

namespace haylen::tweens {

TweenObject::TweenObject(std::shared_ptr<core::Tween> lent, std::shared_ptr<core::PropertyTween> lentProperty) noexcept : tween(std::move(lent)), property(std::move(lentProperty)) {}

// The receiver owns the lent object from here on and ends it with `release`.
TweenClient TweenObject::lend(std::shared_ptr<core::Tween> tween) {
    if (!tween) {
        throw std::invalid_argument("A tween to lend needs a tween.");
    }

    auto* lent = new TweenObject(std::move(tween), nullptr);
    return lent->getClient();
}

TweenClient TweenObject::lend(std::shared_ptr<core::PropertyTween> tween) {
    if (!tween) {
        throw std::invalid_argument("A tween to lend needs a tween.");
    }

    std::shared_ptr<core::Tween> played = tween;
    auto* lent = new TweenObject(std::move(played), std::move(tween));
    return lent->getClient();
}

TweenObject* TweenObject::find(const TweenClient& tween) noexcept {
    return dynamic_cast<TweenObject*>(TweenProvider::findProvider(tween.getObject()));
}

std::string_view TweenObject::getTag() noexcept {
    return tween->getTag();
}

core::ProcessMode TweenObject::getProcessMode() noexcept {
    return tween->resolveProcessMode();
}

TweenClient::TimeSource TweenObject::getTimeSource() noexcept {
    return tween->getTimeSource();
}

core::MotionReduction TweenObject::getMotionReduction() noexcept {
    return tween->getMotionReduction();
}

bool TweenObject::isPlaying() noexcept {
    return tween->isPlaying();
}

bool TweenObject::isActive() noexcept {
    return tween->isActive();
}

bool TweenObject::isOwnerEnded() noexcept {
    return tween->getOwner().isEnded();
}

void TweenObject::advance(float seconds) {
    tween->advance(seconds);
}

void TweenObject::complete(bool callbacks) {
    tween->complete({.callbacks = callbacks});
}

void TweenObject::cancel() {
    tween->cancel();
}

void TweenObject::pause() noexcept {
    tween->pause();
}

void TweenObject::resume() noexcept {
    tween->resume();
}

void TweenObject::release() noexcept {
    delete this;
}

} // namespace haylen::tweens
