#include "scenes/ContractTransition.hpp"

#include <utility>

#include "core/ContractEnums.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "gpu/ImageInfo.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/RenderTargetsClient.hpp"
#include "haylen/scenes/TransitionObject.hpp"

namespace haylen::scenes {

// The transition hears its release first, while the handles that it was given still name the images.
ContractTransition::~ContractTransition() {
    client.release();
    if (owner != 0) {
        engine.getKernel().getLifetimes().end(owner);
    }
}

std::shared_ptr<core::TransitionEffect> ContractTransition::take(core::Engine& engine, TransitionClient transition) {
    if (const TransitionObject* lent = TransitionObject::find(transition)) {
        std::shared_ptr<core::TransitionEffect> effect = lent->getEffect();
        transition.release();
        return effect;
    }

    auto effect = std::make_shared<ContractTransition>(engine, transition);
    effect->readNeeds();
    return effect;
}

void ContractTransition::readNeeds() {
    const TransitionClient::Needs needs = client.getNeeds();
    const bool covers = needs.switchProgress >= 0.0F && needs.switchProgress <= 1.0F;
    const bool exits = needs.exitProgress >= 0.0F && needs.exitProgress <= 1.0F;
    if (!covers || !exits) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The switch progress and the exit progress of a transition run from 0 to 1.");
    }

    switchProgress = needs.switchProgress;
    exitProgress = needs.exitProgress;
    if (!needs.depth) {
        return;
    }

    const auto format = core::ContractEnums::convert<gpu::Device::PixelFormat>(needs.depthFormat, "depth format");
    if (!gpu::ImageInfo::isDepth(format)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A transition that needs the depth of the scenes names a format of depth, such as \"depth32Float\".");
    }

    depthFormat = format;
}

void ContractTransition::render(core::Engine&, const Frames& frames, float progress) {
    const HaylenHandle before = share(outgoing, frames.outgoing);
    const HaylenHandle after = share(incoming, frames.incoming);
    client.render({.outgoing = before, .incoming = after, .progress = progress, .next = nullptr});
}

HaylenHandle ContractTransition::share(Shared& shared, const graphics::RenderTarget& image) {
    if (shared.image == image) {
        return shared.handle;
    }

    const auto targets = engine.getClient<graphics::RenderTargetsClient>();
    if (shared.handle != 0) {
        targets.release(std::exchange(shared.handle, 0));
    }

    shared.image = image;
    if (!image.isValid()) {
        return 0;
    }

    if (owner == 0) {
        owner = engine.getKernel().getLifetimes().create({.parent = 0, .next = nullptr});
    }

    shared.handle = targets.fromInstance({.type = engine.getTypes().get<graphics::RenderTarget>().getId(), .pointer = &shared.image}, owner);
    return shared.handle;
}

} // namespace haylen::scenes
