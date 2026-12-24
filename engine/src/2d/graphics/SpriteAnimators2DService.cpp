#include "2d/graphics/SpriteAnimators2DService.hpp"

#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "animation/ContractStateGraphs.hpp"
#include "core/ContractEnums.hpp"
#include "core/HeldCallback.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/animation/Animation2DPlugin.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/2d/animation/SpriteFrame2D.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/graphics/ContractTextures.hpp"
#include "nodes/NodeKeys.hpp"

namespace haylen::graphics2d {

void SpriteAnimators2DService::start(core::Engine& owner) noexcept {
    engine = &owner;
    animators.start(owner);
}

void SpriteAnimators2DService::stop() {
    animators.stop();
}

HaylenHandle SpriteAnimators2DService::create(HaylenOwner owner, const animation2d::SpriteAnimators2DClient::Options& options) {
    auto made = std::make_shared<animation2d::SpriteAnimator2D>();
    if (options.atlas != 0) {
        const HaylenInstance held = engine->getClient<animation2d::SpriteAtlases2DClient>().getInstance(options.atlas);
        const auto& atlas = *static_cast<const animation2d::SpriteAtlas2D*>(held.pointer);
        for (const std::string& name : atlas.getAnimationNames()) {
            made->add(name, atlas.getAnimation(name));
        }
    }

    engine->getService<animation2d::Animation2DPlugin>().track(made);
    return animators.add(std::move(made), owner);
}

void SpriteAnimators2DService::add(HaylenHandle animator, std::string_view name, HaylenHandle atlas, std::string_view animation) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    const HaylenInstance held = engine->getClient<animation2d::SpriteAtlases2DClient>().getInstance(atlas);
    const auto& frames = *static_cast<const animation2d::SpriteAtlas2D*>(held.pointer);
    core::ContractError::asInvalidResult([&] { played->add(std::string(name), frames.getAnimation(animation)); });
}

void SpriteAnimators2DService::play(HaylenHandle animator, std::string_view name) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    core::ContractError::asInvalidResult([&] { played->play(name); });
}

void SpriteAnimators2DService::restart(HaylenHandle animator, std::string_view name) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    core::ContractError::asInvalidResult([&] { played->play(name, true); });
}

void SpriteAnimators2DService::queue(HaylenHandle animator, std::string_view name) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    core::ContractError::asInvalidResult([&] { played->queue(name); });
}

void SpriteAnimators2DService::clearQueue(HaylenHandle animator) {
    animators.get(animator)->clearQueue();
}

void SpriteAnimators2DService::stop(HaylenHandle animator) {
    animators.get(animator)->stop();
}

void SpriteAnimators2DService::seek(HaylenHandle animator, float time) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    core::ContractError::asInvalidResult([&] { played->seek(time); });
}

void SpriteAnimators2DService::setSpeed(HaylenHandle animator, float speed) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    if (!std::isfinite(speed)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The speed of a sprite animator is a finite number.");
    }

    played->speed = speed;
}

void SpriteAnimators2DService::setPivot(HaylenHandle animator, math::Vec2 pivot) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    if (!std::isfinite(pivot.x) || !std::isfinite(pivot.y)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The pivot of a sprite animator holds finite numbers.");
    }

    played->pivot = pivot;
}

// The seconds and the unit of the animation are checked first, so a failure of a listener stays a failure of its own.
void SpriteAnimators2DService::update(HaylenHandle animator, float deltaSeconds) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    if (!std::isfinite(deltaSeconds)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A sprite animator moves by a finite number of seconds.");
    }

    requireTicks(*played, false);
    played->update(deltaSeconds);
}

void SpriteAnimators2DService::step(HaylenHandle animator, std::uint32_t ticks) {
    const std::shared_ptr<animation2d::SpriteAnimator2D> played = animators.get(animator);
    requireTicks(*played, true);
    played->step(ticks);
}

void SpriteAnimators2DService::requireTicks(const animation2d::SpriteAnimator2D& animator, bool ticks) {
    const std::string& current = animator.getCurrent();
    if (current.empty() || animator.getAnimation(current).countsTicks() == ticks) {
        return;
    }

    throw core::ContractError(HAYLEN_RESULT_INVALID, ticks ? std::format("The animation \"{}\" counts seconds, so \"update\" moves it.", current) : std::format("The animation \"{}\" counts ticks, so \"step\" moves it.", current));
}

animation2d::SpriteAnimators2DClient::State SpriteAnimators2DService::getState(HaylenHandle animator) {
    const std::shared_ptr<const animation2d::SpriteAnimator2D> played = animators.get(animator);
    return {.current = played->getCurrent(), .frame = static_cast<std::uint32_t>(played->getFrame()), .time = static_cast<float>(played->getTime()), .playing = played->isPlaying(), .finished = played->isFinished(), .queuedCount = static_cast<std::uint32_t>(played->getQueuedCount()), .speed = played->speed};
}

void SpriteAnimators2DService::show(HaylenHandle animator, std::uint64_t tree, std::uint64_t node) {
    const std::shared_ptr<const animation2d::SpriteAnimator2D> played = animators.get(animator);
    const nodes::Component component = requireSprite(tree, node);
    const animation2d::SpriteFrame2D* shown = played->getShownFrame();
    if (shown == nullptr) {
        return;
    }

    Sprite2D sprite = plugin.getSprite(component);
    AtlasRegion2D(*shown).apply(sprite, played->getAnimation(played->getCurrent()).texture, played->pivot);
    plugin.setSprite(component, sprite);
}

const animation2d::SpriteFrame2D& SpriteAnimators2DService::requireFrame(const animation2d::SpriteAnimator2D& animator) {
    const animation2d::SpriteFrame2D* shown = animator.getShownFrame();
    if (shown == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The sprite animator shows no frame yet. Play an animation first.");
    }

    return *shown;
}

animation2d::SpriteAnimators2DClient::Frame SpriteAnimators2DService::getFrame(HaylenHandle animator) {
    const std::shared_ptr<const animation2d::SpriteAnimator2D> played = animators.get(animator);
    const animation2d::SpriteFrame2D& shown = requireFrame(*played);
    return {.source = shown.source, .pivot = AtlasRegion2D(shown).getPivot(played->pivot, {})};
}

HaylenHandle SpriteAnimators2DService::getTexture(HaylenHandle animator, HaylenOwner owner) {
    const std::shared_ptr<const animation2d::SpriteAnimator2D> played = animators.get(animator);
    static_cast<void>(requireFrame(*played));
    return graphics::ContractTextures::share(*engine, played->getAnimation(played->getCurrent()).texture, owner);
}

nodes::Component SpriteAnimators2DService::requireSprite(std::uint64_t tree, std::uint64_t node) const {
    return nodes::NodeKeys::requireComponent(*engine, tree, node, plugin.getSpriteType());
}

Sprite2D SpriteAnimators2DService::findSprite(const animation2d::SpriteAnimator2D& animator, std::uint64_t tree, std::uint64_t node) const {
    if (node != 0) {
        return plugin.getSprite(requireSprite(tree, node));
    }

    Sprite2D sprite;
    AtlasRegion2D(requireFrame(animator)).apply(sprite, animator.getAnimation(animator.getCurrent()).texture, animator.pivot);
    return sprite;
}

void SpriteAnimators2DService::getBoxes(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink boxes) {
    const std::shared_ptr<const animation2d::SpriteAnimator2D> played = animators.get(animator);
    const animation2d::SpriteFrame2D& shown = requireFrame(*played);
    const Sprite2D sprite = findSprite(*played, tree, node);
    const AtlasRegion2D region(shown);
    for (const animation2d::SpriteFrame2D::Box& box : shown.boxes) {
        const auto written = animation2d::SpriteAnimators2DClient::Box::toC({.name = box.name, .area = region.getBox(box.name, sprite).value()});
        boxes.write(boxes.user, &written);
    }
}

void SpriteAnimators2DService::getPoints(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink points) {
    const std::shared_ptr<const animation2d::SpriteAnimator2D> played = animators.get(animator);
    const animation2d::SpriteFrame2D& shown = requireFrame(*played);
    const Sprite2D sprite = findSprite(*played, tree, node);
    const AtlasRegion2D region(shown);
    for (const animation2d::SpriteFrame2D::Point& point : shown.points) {
        const auto written = animation2d::SpriteAnimators2DClient::Point::toC({.name = point.name, .position = region.getPoint(point.name, sprite).value()});
        points.write(points.user, &written);
    }
}

HaylenHandle SpriteAnimators2DService::makeStateGraphPlayer(HaylenHandle animator, HaylenHandle graph, HaylenOwner owner) {
    return animation::ContractStateGraphs::makePlayer(*engine, graph, std::make_shared<animation2d::SpriteAnimator2D::StateGraphTarget>(animators.get(animator)), owner);
}

void SpriteAnimators2DService::listen(HaylenHandle animator, animation2d::SpriteAnimators2DClient::Event event, HaylenCallback heard, HaylenOwner owner) {
    using Client = animation2d::SpriteAnimators2DClient;
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of a sprite animator needs a callback.");
    }

    const Client::Event kind = core::ContractEnums::check(event, "event of a sprite animator");
    const std::shared_ptr<animation2d::SpriteAnimator2D> animated = animators.get(animator);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const auto held = std::make_shared<core::HeldCallback>(lifetime, std::move(callback));

    // The slots belong to the signals of the animator, so the animator outlives every call of them.
    const animation2d::SpriteAnimator2D* played = animated.get();
    // clang-format off
    switch (kind) {
    case Client::Event::Frame:
        static_cast<void>(animated->frameEntered.connect([held, played](std::string_view name, std::size_t frame) {
            held->invoke(Client::Moment::toC({.event = Client::Event::Frame, .name = name, .time = static_cast<float>(played->getTime()), .frame = static_cast<std::uint32_t>(frame)}).header);
        }, {.owner = lifetime}));
        break;
    case Client::Event::Event:
        static_cast<void>(animated->eventFired.connect([held, played](std::string_view, std::string_view name, std::size_t frame) {
            held->invoke(Client::Moment::toC({.event = Client::Event::Event, .name = name, .time = static_cast<float>(played->getTime()), .frame = static_cast<std::uint32_t>(frame)}).header);
        }, {.owner = lifetime}));
        break;
    case Client::Event::Complete:
        static_cast<void>(animated->completed.connect([held, played](std::string_view name) {
            held->invoke(Client::Moment::toC({.event = Client::Event::Complete, .name = name, .time = static_cast<float>(played->getTime()), .frame = static_cast<std::uint32_t>(played->getFrame())}).header);
        }, {.owner = lifetime}));
        break;
    }
    // clang-format on
}

HaylenInstance SpriteAnimators2DService::getInstance(HaylenHandle animator) {
    return animators.getInstance(animator);
}

HaylenHandle SpriteAnimators2DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return animators.fromInstance(instance, owner);
}

void SpriteAnimators2DService::release(HaylenHandle animator) {
    animators.release(animator);
}

} // namespace haylen::graphics2d
