#include "2d/animation/Skeletons2DService.hpp"

#include <memory>
#include <utility>

#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::animation2d {

void Skeletons2DService::start(core::Engine& owner) noexcept {
    engine = &owner;
    skeletons.start(owner);
}

void Skeletons2DService::stop() {
    skeletons.stop();
}

HaylenHandle Skeletons2DService::create(HaylenOwner owner, const Skeletons2DClient::Options& options) {
    const HaylenInstance frames = engine->getClient<SpriteAtlases2DClient>().getInstance(options.atlas);
    std::shared_ptr<const SpriteAtlas2D> atlas = static_cast<const SpriteAtlas2D*>(frames.pointer)->shared_from_this();
    // clang-format off
    std::shared_ptr<Skeleton2D> made = core::ContractError::asInvalidResult([&] {
        return std::make_shared<Skeleton2D>(Skeleton2D::parse(core::JsonReader::parse(options.document, kDocument), kDocument, std::move(atlas)));
    });
    // clang-format on
    return skeletons.add(std::move(made), owner);
}

HaylenInstance Skeletons2DService::getInstance(HaylenHandle skeleton) {
    return skeletons.getInstance(skeleton);
}

HaylenHandle Skeletons2DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return skeletons.fromInstance(instance, owner);
}

void Skeletons2DService::release(HaylenHandle skeleton) {
    skeletons.release(skeleton);
}

} // namespace haylen::animation2d
