#include "haylen/scenes/TransitionObject.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

#include "core/ContractEnums.hpp"
#include "haylen/core/TransitionEffect.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/ContractTextures.hpp"

namespace haylen::scenes {

TransitionObject::TransitionObject(core::Engine& engineOfEffect, std::shared_ptr<core::TransitionEffect> lent, math::EasingCurve lentCurve) noexcept : engine(engineOfEffect), effect(std::move(lent)), curve(std::move(lentCurve)) {}

// The receiver owns the lent object from here on and ends it with `release`.
TransitionClient TransitionObject::lend(core::Engine& engine, std::shared_ptr<core::TransitionEffect> effect, math::EasingCurve curve) {
    if (!effect) {
        throw std::invalid_argument("A transition to lend needs an effect.");
    }

    auto* lent = new TransitionObject(engine, std::move(effect), std::move(curve));
    return lent->getClient();
}

TransitionObject* TransitionObject::find(const TransitionClient& transition) noexcept {
    return dynamic_cast<TransitionObject*>(TransitionProvider::findProvider(transition.getObject()));
}

TransitionClient::Needs TransitionObject::getNeeds() {
    TransitionClient::Needs needs{.switchProgress = effect->getSwitchProgress(), .exitProgress = effect->getExitProgress()};
    if (const std::optional<gpu::Device::PixelFormat> format = effect->getDepthFormat()) {
        needs.depth = true;
        needs.depthFormat = core::ContractEnums::convert<gpu::PixelFormat>(*format, "depth format");
    }

    return needs;
}

float TransitionObject::ease(float progress) {
    return curve.apply(progress);
}

void TransitionObject::render(const TransitionClient::Frames& frames) {
    core::TransitionEffect::Frames images{.outgoing = graphics::ContractTextures::getTarget(engine, frames.outgoing), .incoming = {}};
    if (frames.incoming != 0) {
        images.incoming = graphics::ContractTextures::getTarget(engine, frames.incoming);
    }

    effect->render(engine, images, frames.progress);
}

void TransitionObject::release() noexcept {
    delete this;
}

} // namespace haylen::scenes
