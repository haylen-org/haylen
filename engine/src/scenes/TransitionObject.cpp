#include "haylen/scenes/TransitionObject.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/TransitionEffect.hpp"

namespace haylen::scenes {

TransitionObject::TransitionObject(std::shared_ptr<core::TransitionEffect> lent, math::EasingCurve lentCurve) noexcept : effect(std::move(lent)), curve(std::move(lentCurve)) {}

// The receiver owns the lent object from here on and ends it with `release`.
TransitionClient TransitionObject::lend(std::shared_ptr<core::TransitionEffect> effect, math::EasingCurve curve) {
    if (!effect) {
        throw std::invalid_argument("A transition to lend needs an effect.");
    }

    auto* lent = new TransitionObject(std::move(effect), std::move(curve));
    return lent->getClient();
}

TransitionObject* TransitionObject::find(const TransitionClient& transition) noexcept {
    return dynamic_cast<TransitionObject*>(TransitionProvider::findProvider(transition.getObject()));
}

void TransitionObject::release() noexcept {
    delete this;
}

} // namespace haylen::scenes
