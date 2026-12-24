#include "2d/animation/SpriteAtlases2DService.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <string_view>

#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

void SpriteAtlases2DService::start(core::Engine& owner) noexcept {
    engine = &owner;
    atlases.start(owner);
}

void SpriteAtlases2DService::stop() {
    atlases.stop();
}

HaylenHandle SpriteAtlases2DService::create(HaylenOwner owner, const SpriteAtlases2DClient::Options& options) {
    graphics::Texture texture = graphics::ContractTextures::getTexture(*engine, options.texture);
    // clang-format off
    std::shared_ptr<SpriteAtlas2D> made = core::ContractError::asInvalidResult([&] {
        NamedFrames frames;
        for (const HaylenAnimation2DSpriteAtlases2DFrame& given : options.frames) {
            const auto frame = SpriteAtlases2DClient::Frame::fromC(given);
            frames.emplace_back(frame.name, toFrame(frame));
        }

        std::vector<std::pair<std::string, SpriteAnimation2D>> animations;
        for (const HaylenAnimation2DSpriteAtlases2DAnimation& given : options.animations) {
            const auto animation = SpriteAtlases2DClient::Animation::fromC(given);
            animations.emplace_back(animation.name, toAnimation(animation, frames));
        }

        return std::make_shared<SpriteAtlas2D>(SpriteAtlas2D::assemble(std::move(texture), std::move(frames), std::move(animations)));
    });
    // clang-format on
    return atlases.add(std::move(made), owner);
}

HaylenInstance SpriteAtlases2DService::getInstance(HaylenHandle atlas) {
    return atlases.getInstance(atlas);
}

HaylenHandle SpriteAtlases2DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return atlases.fromInstance(instance, owner);
}

void SpriteAtlases2DService::release(HaylenHandle atlas) {
    atlases.release(atlas);
}

SpriteFrame2D SpriteAtlases2DService::toFrame(const SpriteAtlases2DClient::Frame& given) {
    SpriteFrame2D frame{.source = given.source, .offset = given.offset, .originalSize = given.originalSize, .ticks = given.ticks};
    if (frame.originalSize == math::Vec2{}) {
        frame.originalSize = frame.source.getSize();
    }

    if (given.duration != 0.0F) {
        frame.duration = given.duration;
    }

    if (given.hasPivot) {
        frame.pivot = given.pivot;
    }

    for (const HaylenAnimation2DSpriteAtlases2DBox& box : given.boxes) {
        frame.boxes.push_back({.name = std::string(core::ContractValues::fromC(box.name)), .area = core::ContractValues::fromC(box.area)});
    }

    for (const HaylenAnimation2DSpriteAtlases2DPoint& point : given.points) {
        frame.points.push_back({.name = std::string(core::ContractValues::fromC(point.name)), .position = core::ContractValues::fromC(point.position)});
    }

    for (const HaylenString event : given.events) {
        frame.events.emplace_back(core::ContractValues::fromC(event));
    }

    return frame;
}

SpriteAnimation2D SpriteAtlases2DService::toAnimation(const SpriteAtlases2DClient::Animation& given, const NamedFrames& frames) {
    if (given.frames.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animation \"{}\" of the atlas needs at least one frame.", given.name));
    }

    if (given.framesPerSecond < 0.0F || !std::isfinite(given.framesPerSecond)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animation \"{}\" of the atlas needs a positive frame rate, or 0 for the time that each frame gives itself.", given.name));
    }

    SpriteAnimation2D animation{.loop = core::ContractEnums::check(given.loop, "loop of an animation")};
    for (const HaylenString shown : given.frames) {
        const std::string_view name = core::ContractValues::fromC(shown);
        const auto found = std::ranges::find(frames, name, &NamedFrames::value_type::first);
        if (found == frames.end()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animation \"{}\" shows the frame \"{}\", which the atlas lacks.", given.name, name));
        }

        SpriteFrame2D& frame = animation.frames.emplace_back(found->second);
        if (given.framesPerSecond > 0.0F) {
            frame.duration = 1.0F / given.framesPerSecond;
            frame.ticks = 0;
        }
    }

    animation.validate();
    return animation;
}

} // namespace haylen::animation2d
