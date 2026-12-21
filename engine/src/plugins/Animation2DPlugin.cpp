#include "haylen/plugins/Animation2DPlugin.hpp"

#include <memory>
#include <string>
#include <vector>

#include "haylen/2d/animation/SkeletonData.hpp"
#include "haylen/2d/animation/SpriteAtlas.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::plugins {

void Animation2DPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.animation2d");
    definition.setName("2D animation");
    definition.provide(*this);
    definition.hook<&Animation2DPlugin::requestFrames>(core::Stages::kPlatform);
}

struct Animation2DPlugin::DecodedAtlas {
    nlohmann::ordered_json document;
    std::string imagePath;
};

struct Animation2DPlugin::DecodedSkeleton {
    core::Json document;
    std::string atlasPath;
};

// The image of an atlas loads as a texture and the atlas of a skeleton as an atlas, both with the texture options of the asset, so direct loads share them.
void Animation2DPlugin::start(core::Engine& engine) {
    assets::Manager& manager = engine.getAssets();
    const std::vector<std::string> textureOptions(graphics::TextureAssetOptions::kKeys.begin(), graphics::TextureAssetOptions::kKeys.end());

    // clang-format off
    manager.addType<std::shared_ptr<animation2d::SpriteAtlas>, DecodedAtlas, animation2d::SpriteAtlas>({
        .name = "spriteAtlas2d",
        .options = textureOptions,
        .normalize = [&manager](const core::Json& options) { return manager.normalizeOptions("texture", options); },
        .decode = [](assets::Manager::Request& request) {
            DecodedAtlas decoded{.document = nlohmann::ordered_json::parse(request.bytes.begin(), request.bytes.end())};
            decoded.imagePath = io::Path::join(io::Path::directory(request.path), animation2d::SpriteAtlas::imagePath(decoded.document));
            return decoded;
        },
        .finalize = [&manager](DecodedAtlas decoded, const assets::Manager::Request& request) {
            const graphics::Texture texture = manager.load<graphics::Texture>("texture", decoded.imagePath, request.options);
            return std::make_shared<animation2d::SpriteAtlas>(animation2d::SpriteAtlas::parse(decoded.document, texture));
        },
        .dependencies = [](const DecodedAtlas& decoded, const assets::Manager::Request& request) {
            return std::vector<assets::Manager::Dependency>{{.type = "texture", .path = decoded.imagePath, .options = request.options}};
        },
    }, getLifetime());

    manager.addType<std::shared_ptr<animation2d::SkeletonData>, DecodedSkeleton, animation2d::SkeletonData>({
        .name = "skeleton2d",
        .extensions = {".skeleton"},
        .options = textureOptions,
        .normalize = [&manager](const core::Json& options) { return manager.normalizeOptions("texture", options); },
        .decode = [](assets::Manager::Request& request) {
            const std::string text(request.bytes.begin(), request.bytes.end());
            DecodedSkeleton decoded{.document = core::JsonReader::parse(text, request.path)};
            decoded.atlasPath = io::Path::join(io::Path::directory(request.path), animation2d::SkeletonData::atlasPath(decoded.document, request.path));
            return decoded;
        },
        .finalize = [&manager](DecodedSkeleton decoded, const assets::Manager::Request& request) {
            const auto atlas = manager.load<std::shared_ptr<animation2d::SpriteAtlas>>("spriteAtlas2d", decoded.atlasPath, request.options);
            return std::make_shared<animation2d::SkeletonData>(animation2d::SkeletonData::parse(decoded.document, request.path, atlas));
        },
        .dependencies = [](const DecodedSkeleton& decoded, const assets::Manager::Request& request) {
            return std::vector<assets::Manager::Dependency>{{.type = "spriteAtlas2d", .path = decoded.atlasPath, .options = request.options}};
        },
    }, getLifetime());
    // clang-format on
}

void Animation2DPlugin::stop(core::Engine&) {
    animators.clear();
    skeletons.clear();
    batches.clear();
}

void Animation2DPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext&) {
    if (isMoving()) {
        engine.getFrames().requestFrame(getLifetime());
    }
}

bool Animation2DPlugin::isMoving() const {
    return animators.any([](const animation2d::Animator& animator) { return animator.isPlaying() && !animator.isFinished() && animator.speed != 0.0F; }) || skeletons.any([](const animation2d::Skeleton& skeleton) { return skeleton.isPlaying(); }) || batches.any([](const animation2d::BatchAnimator2D& batch) { return batch.isPlaying(); });
}

void Animation2DPlugin::track(const std::shared_ptr<animation2d::Animator>& animator) {
    animators.add(animator);
}

void Animation2DPlugin::track(const std::shared_ptr<animation2d::Skeleton>& skeleton) {
    skeletons.add(skeleton);
}

void Animation2DPlugin::track(const std::shared_ptr<animation2d::BatchAnimator2D>& batch) {
    batches.add(batch);
}

} // namespace haylen::plugins
