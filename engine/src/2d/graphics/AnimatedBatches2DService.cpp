#include "2d/graphics/AnimatedBatches2DService.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

#include "2d/graphics/Materials2DService.hpp"
#include "animation/ContractStateGraphs.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/HeldCallback.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/graphics/ContractTextures.hpp"

namespace haylen::graphics2d {

void AnimatedBatches2DService::start(core::Engine& owner) noexcept {
    engine = &owner;
    batches.start(owner);
}

void AnimatedBatches2DService::stop() {
    batches.stop();
}

AnimatedBatches2DClient::Sprite AnimatedBatches2DService::getDefaults() noexcept {
    const SpriteInstance2D sprite;
    return {.speed = 1.0F, .scale = {1.0F, 1.0F}, .color = sprite.color, .flash = sprite.flash};
}

AnimatedBatches2DClient::Draw AnimatedBatches2DService::getDefaultDraw() noexcept {
    const DrawOrder2D order;
    return {.visibility = order.visibility, .blend = DrawLists2DClient::Blend::Alpha, .shininess = order.shininess, .lightMask = order.lightMask};
}

HaylenHandle AnimatedBatches2DService::create(HaylenOwner owner, const AnimatedBatches2DClient::Options& options) {
    if ((options.atlas == 0) == (options.texture == 0)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An animated batch starts from an atlas or from a texture. Name one of the two.");
    }

    std::shared_ptr<AnimatedBatch2D> made;
    if (options.atlas == 0) {
        made = std::make_shared<AnimatedBatch2D>(graphics::ContractTextures::getTexture(*engine, options.texture));
    } else {
        const HaylenInstance held = engine->getClient<animation2d::SpriteAtlases2DClient>().getInstance(options.atlas);
        const auto& atlas = *static_cast<const animation2d::SpriteAtlas2D*>(held.pointer);
        made = std::make_shared<AnimatedBatch2D>(atlas.getTexture());
        for (const std::string& name : atlas.getAnimationNames()) {
            core::ContractError::asInvalidResult([&] { made->addAnimation(name, atlas.getAnimation(name)); });
        }
    }

    engine->getService<animation2d::Animation2DPlugin>().track(shareAnimator(made));
    return batches.add(std::move(made), owner);
}

void AnimatedBatches2DService::addAnimation(HaylenHandle batch, std::string_view name, HaylenHandle atlas, std::string_view animation) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    const HaylenInstance held = engine->getClient<animation2d::SpriteAtlases2DClient>().getInstance(atlas);
    const auto& frames = *static_cast<const animation2d::SpriteAtlas2D*>(held.pointer);
    core::ContractError::asInvalidResult([&] { crowd->addAnimation(std::string(name), frames.getAnimation(animation)); });
}

void AnimatedBatches2DService::getAnimations(HaylenHandle batch, HaylenSink animations) {
    for (const std::string& name : batches.get(batch)->getAnimator().getAnimationNames()) {
        const auto written = AnimatedBatches2DClient::Animation::toC({.name = name});
        animations.write(animations.user, &written);
    }
}

void AnimatedBatches2DService::reserve(HaylenHandle batch, std::uint32_t count) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    core::ContractError::asInvalidResult([&] { crowd->reserve(count); });
}

std::uint32_t AnimatedBatches2DService::add(HaylenHandle batch, const AnimatedBatches2DClient::Sprite& sprite, std::uint32_t count) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    const std::size_t first = crowd->size();
    if (count > SpriteBatch2D::kMaxSprites - first) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("An animated batch holds at most {} sprites.", SpriteBatch2D::kMaxSprites));
    }

    requireAnimation(*crowd, sprite.animation);
    const SpriteInstance2D instance = toInstance(sprite);
    for (std::uint32_t added = 0; added < count; ++added) {
        const std::size_t index = crowd->add(instance, sprite.animation, sprite.speed);
        crowd->setScale(index, sprite.scale);
    }

    return static_cast<std::uint32_t>(first);
}

void AnimatedBatches2DService::set(HaylenHandle batch, std::uint32_t sprite, const AnimatedBatches2DClient::Sprite& value) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, sprite, 1);
    requireAnimation(*crowd, value.animation);
    const SpriteInstance2D instance = toInstance(value);

    animation2d::BatchAnimator2D& animator = crowd->getAnimator();
    animator.play(sprite, value.animation);
    animator.setSpeed(sprite, value.speed);
    crowd->setScale(sprite, value.scale);
    crowd->set(sprite, instance);
}

AnimatedBatches2DClient::Sprite AnimatedBatches2DService::get(HaylenHandle batch, std::uint32_t sprite) {
    const std::shared_ptr<const AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, sprite, 1);
    const SpriteInstance2D& shown = crowd->get(sprite);
    const animation2d::BatchAnimator2D& animator = crowd->getAnimator();
    return {
        .animation = animator.getAnimation(sprite),
        .speed = animator.getSpeed(sprite),
        .scale = crowd->getScale(sprite),
        .position = shown.position,
        .rotation = shown.rotation,
        .tilt = shown.tilt,
        .color = shown.color,
        .flash = shown.flash,
        .flipHorizontal = shown.flip.horizontal,
        .flipVertical = shown.flip.vertical,
        .flipDiagonal = shown.flip.diagonal,
    };
}

AnimatedBatches2DClient::State AnimatedBatches2DService::getState(HaylenHandle batch, std::uint32_t sprite) {
    const std::shared_ptr<const AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, sprite, 1);
    const SpriteInstance2D& shown = crowd->get(sprite);
    const animation2d::BatchAnimator2D& animator = crowd->getAnimator();
    return {.animation = animator.getAnimation(sprite), .frame = static_cast<std::uint32_t>(animator.getFrame(sprite)), .time = animator.getTime(sprite), .source = shown.source, .size = shown.size, .pivot = shown.pivot};
}

std::uint32_t AnimatedBatches2DService::getCount(HaylenHandle batch) {
    return static_cast<std::uint32_t>(batches.get(batch)->size());
}

void AnimatedBatches2DService::remove(HaylenHandle batch, std::span<const std::uint32_t> sprites) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireSprites(*crowd, sprites);
    removed.assign(sprites.begin(), sprites.end());
    std::ranges::sort(removed);
    const auto twice = std::ranges::adjacent_find(removed);
    if (twice != removed.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The list of sprites to remove names the sprite {} twice.", *twice));
    }

    crowd->remove(removed);
}

void AnimatedBatches2DService::clear(HaylenHandle batch) {
    batches.get(batch)->clear();
}

void AnimatedBatches2DService::writeFields(HaylenHandle batch, std::span<const std::uint32_t> fields, std::uint32_t first, varn_dataview* values) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    const std::span<const float> floats = core::ContractViews::getFloats(values, "The fields of an animated batch");
    requireRange(*crowd, first, 0);
    const SpriteLayout2D layout = toLayout(fields);
    core::ContractError::asInvalidResult([&] { crowd->writeFields(floats, layout, first); });
}

void AnimatedBatches2DService::readFields(HaylenHandle batch, std::span<const std::uint32_t> fields, std::uint32_t first, varn_dataview* values) {
    const std::shared_ptr<const AnimatedBatch2D> crowd = batches.get(batch);
    const std::span<float> floats = core::ContractViews::getFloats(values, "The fields of an animated batch");
    requireRange(*crowd, first, 0);
    crowd->readFields(floats, toLayout(fields), first);
}

void AnimatedBatches2DService::setSpeeds(HaylenHandle batch, std::uint32_t first, std::span<const float> speeds) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, first, speeds.size());
    requireFinite(speeds, "speeds");
    for (std::size_t index = 0; index < speeds.size(); ++index) {
        crowd->getAnimator().setSpeed(first + index, speeds[index]);
    }
}

void AnimatedBatches2DService::setScales(HaylenHandle batch, std::uint32_t first, std::span<const HaylenVec2> scales) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, first, scales.size());
    for (const HaylenVec2& scale : scales) {
        requireFinite(std::array{scale.x, scale.y}, "scales");
    }

    for (std::size_t index = 0; index < scales.size(); ++index) {
        crowd->setScale(first + index, core::ContractValues::fromC(scales[index]));
    }
}

void AnimatedBatches2DService::setPartColors(HaylenHandle batch, std::uint32_t first, std::span<const HaylenGraphics2DAnimatedBatches2DPartColors> colors) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, first, colors.size());
    for (std::size_t index = 0; index < colors.size(); ++index) {
        const auto parts = AnimatedBatches2DClient::PartColors::fromC(colors[index]);
        crowd->setPartColors(first + index, {.red = parts.red, .green = parts.green, .blue = parts.blue, .yellow = parts.yellow});
    }
}

void AnimatedBatches2DService::play(HaylenHandle batch, std::span<const std::uint32_t> sprites, std::string_view animation) {
    playAll(*batches.get(batch), sprites, animation, false);
}

void AnimatedBatches2DService::restart(HaylenHandle batch, std::span<const std::uint32_t> sprites, std::string_view animation) {
    playAll(*batches.get(batch), sprites, animation, true);
}

void AnimatedBatches2DService::playAll(AnimatedBatch2D& batch, std::span<const std::uint32_t> sprites, std::string_view animation, bool restart) {
    requireSprites(batch, sprites);
    requireAnimation(batch, animation);
    for (const std::uint32_t sprite : sprites) {
        batch.getAnimator().play(sprite, animation, restart);
    }
}

void AnimatedBatches2DService::seek(HaylenHandle batch, std::uint32_t first, std::span<const double> times) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, first, times.size());
    requireFinite(times, "times");
    for (std::size_t index = 0; index < times.size(); ++index) {
        crowd->getAnimator().seek(first + index, times[index]);
    }
}

// The seconds and the unit of the animations are checked first, so a failure of a listener stays a failure of its own.
void AnimatedBatches2DService::update(HaylenHandle batch, float deltaSeconds) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireFinite({&deltaSeconds, 1}, "seconds");
    if (!crowd->getAnimator().canUpdate()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The animations of the animated batch count ticks, so \"step\" moves it.");
    }

    crowd->getAnimator().update(deltaSeconds, &engine->getJobs());
}

void AnimatedBatches2DService::step(HaylenHandle batch, std::uint32_t ticks) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    if (!crowd->getAnimator().canStep()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The animations of the animated batch count seconds, so \"update\" moves it.");
    }

    crowd->getAnimator().step(ticks, &engine->getJobs());
}

// A listener may move the batch again, so each call hands over a list of its own.
void AnimatedBatches2DService::listen(HaylenHandle batch, HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of an animated batch needs a callback.");
    }

    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const auto held = std::make_shared<core::HeldCallback>(lifetime, std::move(callback));

    // clang-format off
    static_cast<void>(crowd->getAnimator().completed.connect([held](std::span<const std::size_t> ended) {
        std::vector<std::uint32_t> sprites;
        sprites.reserve(ended.size());
        for (const std::size_t sprite : ended) {
            sprites.push_back(static_cast<std::uint32_t>(sprite));
        }

        held->invoke(AnimatedBatches2DClient::Completed::toC({.sprites = sprites}).header);
    }, {.owner = lifetime}));
    // clang-format on
}

void AnimatedBatches2DService::draw(HaylenHandle batch, const AnimatedBatches2DClient::Draw& options) {
    const std::shared_ptr<const AnimatedBatch2D> crowd = batches.get(batch);
    const DrawOrder2D order = toOrder(options);
    try {
        crowd->draw(renderer, order);
    } catch (const std::logic_error& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

HaylenHandle AnimatedBatches2DService::makeStateGraphPlayer(HaylenHandle batch, std::uint32_t sprite, HaylenHandle graph, HaylenOwner owner) {
    const std::shared_ptr<AnimatedBatch2D> crowd = batches.get(batch);
    requireRange(*crowd, sprite, 1);
    return animation::ContractStateGraphs::makePlayer(*engine, graph, std::make_shared<animation2d::BatchAnimator2D::StateGraphTarget>(shareAnimator(crowd), sprite), owner);
}

HaylenHandle AnimatedBatches2DService::getTexture(HaylenHandle batch, HaylenOwner owner) {
    return graphics::ContractTextures::share(*engine, batches.get(batch)->getTexture(), owner);
}

HaylenInstance AnimatedBatches2DService::getInstance(HaylenHandle batch) {
    return batches.getInstance(batch);
}

HaylenHandle AnimatedBatches2DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return batches.fromInstance(instance, owner);
}

void AnimatedBatches2DService::release(HaylenHandle batch) {
    batches.release(batch);
}

void AnimatedBatches2DService::requireSprites(const AnimatedBatch2D& batch, std::span<const std::uint32_t> sprites) {
    for (const std::uint32_t sprite : sprites) {
        requireRange(batch, sprite, 1);
    }
}

void AnimatedBatches2DService::requireRange(const AnimatedBatch2D& batch, std::uint32_t first, std::size_t count) {
    if (first > batch.size() || count > batch.size() - first) {
        const std::size_t missing = std::max<std::size_t>(first, batch.size());
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animated batch has no sprite {}. It holds {} sprites, counted from 0.", missing, batch.size()));
    }
}

void AnimatedBatches2DService::requireAnimation(const AnimatedBatch2D& batch, std::string_view name) {
    if (!batch.getAnimator().hasAnimation(name)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The animated batch has no animation \"{}\".", name));
    }
}

void AnimatedBatches2DService::requireFinite(std::span<const float> values, std::string_view what) {
    requireNumbers(std::ranges::all_of(values, [](float value) { return std::isfinite(value); }), what);
}

void AnimatedBatches2DService::requireFinite(std::span<const double> values, std::string_view what) {
    requireNumbers(std::ranges::all_of(values, [](double value) { return std::isfinite(value); }), what);
}

void AnimatedBatches2DService::requireNumbers(bool finite, std::string_view what) {
    if (!finite) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The {} of an animated batch are finite numbers.", what));
    }
}

SpriteInstance2D AnimatedBatches2DService::toInstance(const AnimatedBatches2DClient::Sprite& sprite) {
    requireFinite(std::array{sprite.speed, sprite.scale.x, sprite.scale.y, sprite.position.x, sprite.position.y, sprite.rotation, sprite.tilt}, "sprites");
    return {.position = sprite.position, .rotation = sprite.rotation, .tilt = sprite.tilt, .color = sprite.color, .flash = sprite.flash, .flip = {.horizontal = sprite.flipHorizontal, .vertical = sprite.flipVertical, .diagonal = sprite.flipDiagonal}};
}

// A list longer than the fields names one twice, so the layout of a list as long as the room refuses it.
SpriteLayout2D AnimatedBatches2DService::toLayout(std::span<const std::uint32_t> fields) {
    std::array<SpriteLayout2D::Field, core::EnumNames<SpriteLayout2D::Field>::kNames.size() + 1> named{};
    const std::size_t count = std::min(fields.size(), named.size());
    for (std::size_t index = 0; index < count; ++index) {
        named[index] = core::ContractEnums::convert<SpriteLayout2D::Field>(static_cast<AnimatedBatches2DClient::Field>(fields[index]), "field");
    }

    return core::ContractError::asInvalidResult([&] { return SpriteLayout2D(std::span(named).first(count)); });
}

DrawOrder2D AnimatedBatches2DService::toOrder(const AnimatedBatches2DClient::Draw& options) const {
    if (options.lightMask > std::numeric_limits<std::uint8_t>::max()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The light mask of a draw holds 8 bits, up to 255, and not {}.", options.lightMask));
    }

    return {
        .layer = options.layer,
        .depth = options.depth,
        .sortOffset = options.sortOffset,
        .sortId = options.sortId,
        .visibility = options.visibility,
        .blend = core::ContractEnums::convert<graphics::BlendMode::Type>(options.blend, "blend"),
        .material = materials.get(options.material),
        .partMask = findTexture(options.partMask),
        .normalMap = findTexture(options.normalMap),
        .specular = options.specular,
        .shininess = options.shininess,
        .emission = options.emission,
        .lightMask = static_cast<std::uint8_t>(options.lightMask),
        .unshaded = options.unshaded,
        .distortion = options.distortion,
    };
}

graphics::Texture AnimatedBatches2DService::findTexture(HaylenHandle texture) const {
    return texture == 0 ? graphics::Texture{} : graphics::ContractTextures::getTexture(*engine, texture);
}

std::shared_ptr<animation2d::BatchAnimator2D> AnimatedBatches2DService::shareAnimator(const std::shared_ptr<AnimatedBatch2D>& batch) {
    return {batch, &batch->getAnimator()};
}

} // namespace haylen::graphics2d
