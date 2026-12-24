#include "3d/animation/TimelinePlayers3DService.hpp"

#include <cmath>
#include <format>
#include <memory>
#include <utility>

#include "3d/nodes/NodeKeys3D.hpp"
#include "core/ContractEnums.hpp"
#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Timeline3D.hpp"
#include "haylen/3d/animation/Timelines3DClient.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/animation/Event.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "nodes/NodeKeys.hpp"

namespace haylen::animation3d {

TimelinePlayers3DService::TimelinePlayers3DService(Animation3DPlugin& animationPlugin) noexcept : plugin(animationPlugin) {}

void TimelinePlayers3DService::start(core::Engine& owner) noexcept {
    engine = &owner;
    players.start(owner);
}

void TimelinePlayers3DService::stop() {
    players.stop();
}

HaylenHandle TimelinePlayers3DService::create(HaylenOwner owner, const TimelinePlayers3DClient::Options& options) {
    const std::shared_ptr<nodes3d::NodeTree3D> tree = nodes3d::NodeKeys3D::requireTree(*engine, options.tree);
    const nodes3d::Node3D root = nodes3d::Node3D::from(nodes::NodeKeys::require(*tree, options.root));
    std::shared_ptr<const Timeline3D> timeline = static_cast<const Timeline3D*>(engine->getClient<Timelines3DClient>().getInstance(options.timeline).pointer)->shared_from_this();
    const nodes::ComponentTypes& types = nodes::NodeKeys::requirePlugin(*engine).getComponentTypes();

    // clang-format off
    std::shared_ptr<TimelinePlayer3D> made = core::ContractError::asInvalidResult([&] {
        return std::make_shared<TimelinePlayer3D>(std::move(timeline), root, types, TimelinePlayer3D::Options{.paused = options.paused, .time = options.time});
    });
    // clang-format on
    plugin.track(made);
    return players.add(std::move(made), owner);
}

void TimelinePlayers3DService::play(HaylenHandle player) {
    const std::shared_ptr<TimelinePlayer3D> played = players.get(player);
    played->play();
}

void TimelinePlayers3DService::pause(HaylenHandle player) {
    const std::shared_ptr<TimelinePlayer3D> played = players.get(player);
    played->pause();
}

void TimelinePlayers3DService::stop(HaylenHandle player) {
    const std::shared_ptr<TimelinePlayer3D> played = players.get(player);
    played->stop();
}

// The time is checked first, so a failure of a listener of the cut stays a failure of its own.
void TimelinePlayers3DService::setTime(HaylenHandle player, float time) {
    const std::shared_ptr<TimelinePlayer3D> played = players.get(player);
    const float duration = played->getTimeline()->getDuration();
    if (!(time >= 0.0F && time <= duration)) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The time of a timeline player lies within its timeline, from 0 to {} seconds.", duration));
    }

    played->setTime(time);
}

void TimelinePlayers3DService::setSpeed(HaylenHandle player, float speed) {
    const std::shared_ptr<TimelinePlayer3D> played = players.get(player);
    core::ContractError::asInvalidResult([&] { played->setSpeed(speed); });
}

void TimelinePlayers3DService::setLoop(HaylenHandle player, animation::Loop loop) {
    players.get(player)->setLoop(core::ContractEnums::check(loop, "loop of a timeline player"));
}

// The seconds are checked first, as the time of `setTime` is.
void TimelinePlayers3DService::update(HaylenHandle player, float deltaSeconds) {
    const std::shared_ptr<TimelinePlayer3D> played = players.get(player);
    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A timeline player moves by a finite number of zero or more seconds.");
    }

    played->update(deltaSeconds);
}

TimelinePlayers3DClient::State TimelinePlayers3DService::getState(HaylenHandle player) {
    const std::shared_ptr<const TimelinePlayer3D> played = players.get(player);
    const Timeline3D& timeline = *played->getTimeline();
    return {.name = timeline.getName(), .duration = timeline.getDuration(), .time = played->getTime(), .speed = played->getSpeed(), .loop = played->getLoop(), .paused = played->isPaused(), .finished = played->isFinished(), .camera = toKey(played->getCamera())};
}

std::uint64_t TimelinePlayers3DService::toKey(const nodes3d::Node3D& camera) noexcept {
    return camera.isValid() ? camera.getKey() : 0;
}

void TimelinePlayers3DService::listen(HaylenHandle player, TimelinePlayers3DClient::Event event, HaylenCallback heard, HaylenOwner owner) {
    using Client = TimelinePlayers3DClient;
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of a timeline player needs a callback.");
    }

    const Client::Event kind = core::ContractEnums::check(event, "event of a timeline player");
    const std::shared_ptr<TimelinePlayer3D> playing = players.get(player);
    core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));

    // The slots belong to the signals of the player, so the player outlives every call of them.
    const TimelinePlayer3D* played = playing.get();
    // clang-format off
    switch (kind) {
    case Client::Event::Event:
        static_cast<void>(playing->eventFired.connect([held](const animation::Event& fired) {
            held->invoke(Client::Moment::toC({.event = Client::Event::Event, .name = fired.name, .time = fired.time, .data = core::VariantJson::fromJson(fired.data)}).header);
        }, {.owner = lifetime}));
        break;
    case Client::Event::Complete:
        static_cast<void>(playing->completed.connect([held](const animation::Event& ended) {
            held->invoke(Client::Moment::toC({.event = Client::Event::Complete, .name = ended.name, .time = ended.time}).header);
        }, {.owner = lifetime}));
        break;
    case Client::Event::CameraCut:
        static_cast<void>(playing->cameraCut.connect([held, played](const TimelinePlayer3D::CameraCut& cut) {
            held->invoke(Client::Moment::toC({.event = Client::Event::CameraCut, .name = played->getTimeline()->getName(), .time = cut.time, .camera = toKey(cut.camera)}).header);
        }, {.owner = lifetime}));
        break;
    }
    // clang-format on
}

HaylenInstance TimelinePlayers3DService::getInstance(HaylenHandle player) {
    return players.getInstance(player);
}

HaylenHandle TimelinePlayers3DService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    return players.fromInstance(instance, owner);
}

void TimelinePlayers3DService::release(HaylenHandle player) {
    players.release(player);
}

} // namespace haylen::animation3d
