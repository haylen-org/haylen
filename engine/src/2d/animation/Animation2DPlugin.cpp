#include "haylen/2d/animation/Animation2DPlugin.hpp"

#include <memory>
#include <string>
#include <vector>

#include "2d/animation/AnimatorComponent2D.hpp"
#include "2d/animation/Animators2DService.hpp"
#include "2d/animation/SkeletonModifiers2DService.hpp"
#include "2d/animation/Skeletons2DService.hpp"
#include "2d/animation/SpriteAtlases2DService.hpp"
#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/2d/animation/Skeleton2D.hpp"
#include "haylen/2d/animation/SkeletonModifiers2DClient.hpp"
#include "haylen/2d/animation/Skeletons2DClient.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/animation/AnimationPlugin.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodesPlugin.hpp"

namespace haylen::animation2d {

Animation2DPlugin::Animation2DPlugin() : skeletonModifiersService(std::make_unique<SkeletonModifiers2DService>(skeletonModifiers)), animators(std::make_unique<Animators2DService>(*this)), skeletons(std::make_unique<Skeletons2DService>()), atlases(std::make_unique<SpriteAtlases2DService>()) {}

Animation2DPlugin::~Animation2DPlugin() = default;

void Animation2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.animation2d");
    definition.setName("2D animation");
    definition.provide(*this);
    definition.provide(SkeletonModifiers2DClient::kName, skeletonModifiersService->getObject());
    definition.provide(Animators2DClient::kName, animators->getObject());
    definition.provide(Skeletons2DClient::kName, skeletons->getObject());
    definition.provide(SpriteAtlases2DClient::kName, atlases->getObject());
    definition.require(animation::AnimationPlugin::kService, animationObject);
    definition.require(nodes::NodesPlugin::kService, nodesObject, core::PluginDefinition::Need::Optional);
    definition.hook<&Animation2DPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&Animation2DPlugin::update>(core::Stages::kUpdate);
}

struct Animation2DPlugin::DecodedAtlas {
    nlohmann::ordered_json document;
    std::string imagePath{};
};

struct Animation2DPlugin::DecodedSkeleton {
    core::Json document;
    std::string atlasPath{};
};

// The image of an atlas loads as a texture and the atlas of a skeleton as an atlas, both with the texture options of the asset, so direct loads share them.
void Animation2DPlugin::start(core::Engine& engine) {
    assets::Manager& manager = engine.getAssets();
    const std::vector<std::string> textureOptions(graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end());

    // clang-format off
    manager.addType<std::shared_ptr<SpriteAtlas2D>, DecodedAtlas, SpriteAtlas2D>({
        .name = "spriteAtlas2d",
        .options = textureOptions,
        .normalize = [&manager](const core::Json& options) { return manager.normalizeOptions("texture", options); },
        .decode = [](assets::Manager::Request& request) {
            DecodedAtlas decoded{.document = nlohmann::ordered_json::parse(request.bytes.begin(), request.bytes.end())};
            decoded.imagePath = io::Path::join(io::Path::directory(request.path), SpriteAtlas2D::imagePath(decoded.document));
            return decoded;
        },
        .finalize = [&manager](DecodedAtlas decoded, const assets::Manager::Request& request) {
            const graphics::Texture texture = manager.load<graphics::Texture>("texture", decoded.imagePath, request.options);
            return std::make_shared<SpriteAtlas2D>(SpriteAtlas2D::parse(decoded.document, texture));
        },
        .dependencies = [](const DecodedAtlas& decoded, const assets::Manager::Request& request) {
            return std::vector<assets::Manager::Dependency>{{.type = "texture", .path = decoded.imagePath, .options = request.options}};
        },
    }, getLifetime());

    manager.addType<std::shared_ptr<Skeleton2D>, DecodedSkeleton, Skeleton2D>({
        .name = "skeleton2d",
        .extensions = {".skeleton2d"},
        .options = textureOptions,
        .normalize = [&manager](const core::Json& options) { return manager.normalizeOptions("texture", options); },
        .decode = [](assets::Manager::Request& request) {
            const std::string text(request.bytes.begin(), request.bytes.end());
            DecodedSkeleton decoded{.document = core::JsonReader::parse(text, request.path)};
            decoded.atlasPath = io::Path::join(io::Path::directory(request.path), Skeleton2D::atlasPath(decoded.document, request.path));
            return decoded;
        },
        .finalize = [&manager](DecodedSkeleton decoded, const assets::Manager::Request& request) {
            const auto atlas = manager.load<std::shared_ptr<SpriteAtlas2D>>("spriteAtlas2d", decoded.atlasPath, request.options);
            return std::make_shared<Skeleton2D>(Skeleton2D::parse(decoded.document, request.path, atlas));
        },
        .dependencies = [](const DecodedSkeleton& decoded, const assets::Manager::Request& request) {
            return std::vector<assets::Manager::Dependency>{{.type = "spriteAtlas2d", .path = decoded.atlasPath, .options = request.options}};
        },
    }, getLifetime());

    engine.getTypes().add<SpriteAtlas2D>();
    engine.getTypes().add<Skeleton2D>();
    engine.getTypes().add<SpriteAnimator2D>();
    manager.addKind<std::shared_ptr<SpriteAtlas2D>, SpriteAtlas2D>("spriteAtlas2d", engine.getTypes(), [](SpriteAtlas2D& atlas, const assets::Manager::Request&) { return atlas.shared_from_this(); });
    manager.addKind<std::shared_ptr<Skeleton2D>, Skeleton2D>("skeleton2d", engine.getTypes(), [](Skeleton2D& skeleton, const assets::Manager::Request&) { return skeleton.shared_from_this(); });
    // clang-format on

    skeletonModifiersService->start(core::Owners(engine.getKernel()));
    animators->start(engine);
    skeletons->start(engine);
    atlases->start(engine);

    // An app that leaves out the nodes has no trees, so the type joins no registry of component types.
    animatorType = std::make_shared<AnimatorComponent2D>(engine.getTypes(), engine.getService<animation::AnimationPlugin>());
    if (nodes::NodesPlugin* plugin = engine.findService<nodes::NodesPlugin>()) {
        plugin->getComponentTypes().add(animatorType);
    }
}

void Animation2DPlugin::stop(core::Engine&) {
    spriteAnimators.clear();
    clipPlayers.clear();
    batches.clear();
    skeletons->stop();
    atlases->stop();
    skeletonModifiersService->stop();
    skeletonModifiers = {};
}

void Animation2DPlugin::update(core::Engine&, const core::Plugin::StageContext&) {
    animatorType->applyModifiers();
    animatorType->deliverEvents();
}

void Animation2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Animation2DPlugin::isMoving() const {
    return spriteAnimators.any([](const SpriteAnimator2D& animator) { return animator.isPlaying() && !animator.isFinished() && animator.speed != 0.0F; }) || clipPlayers.any([](const ClipPlayer2D& player) { return player.isMoving(); }) || batches.any([](const BatchAnimator2D& batch) { return batch.isPlaying(); });
}

void Animation2DPlugin::track(const std::shared_ptr<SpriteAnimator2D>& animator) {
    spriteAnimators.add(animator);
}

void Animation2DPlugin::track(const std::shared_ptr<ClipPlayer2D>& player) {
    clipPlayers.add(player);
}

void Animation2DPlugin::track(const std::shared_ptr<BatchAnimator2D>& batch) {
    batches.add(batch);
}

std::shared_ptr<const nodes::ComponentType> Animation2DPlugin::getAnimatorType() const noexcept {
    return animatorType;
}

} // namespace haylen::animation2d
