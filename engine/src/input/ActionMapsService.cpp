#include "input/ActionMapsService.hpp"

#include <cstddef>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/ContractEnums.hpp"
#include "core/VariantJson.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/Playback.hpp"
#include "input/PlaybacksService.hpp"
#include "input/RecordingsService.hpp"

namespace haylen::input {

void ActionMapsService::start(core::Engine& owner) {
    engine = &owner;
    type = owner.getTypes().add<ActionMap>().getId();
}

HaylenHandle ActionMapsService::create(HaylenOwner owner, const ActionMapsClient::Devices& options) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    return entries.add(core::ContractError::asInvalidResult([&] { return maps.create(toDevices(options)); }), lifetime);
}

HaylenHandle ActionMapsService::fromUser(std::uint32_t user, HaylenOwner owner) {
    const Users::User* found = maps.getUsers().findUser(user);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The user {} was removed or its owner ended.", user));
    }

    return entries.add(found->actions, engine->getKernel().getLifetimes().toLifetime(owner));
}

HaylenHandle ActionMapsService::fromInstance(HaylenInstance instance, HaylenOwner owner) {
    if (instance.pointer == nullptr || instance.type != type) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no action map. Pass an object of the registered type \"ActionMap\", such as the one that \"input.newActionMap\" returns.");
    }

    return entries.add(static_cast<ActionMap*>(instance.pointer)->shared_from_this(), engine->getKernel().getLifetimes().toLifetime(owner));
}

HaylenInstance ActionMapsService::getInstance(HaylenHandle map) {
    return {.type = type, .pointer = &require(map)};
}

void ActionMapsService::release(HaylenHandle map) {
    if (map == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The default action map belongs to the app, so no plugin releases it. Release only the handles that \"ActionMaps\" returned.");
    }

    entries.remove(map, std::format("The action map {}", map));
}

void ActionMapsService::setDevices(HaylenHandle map, const ActionMapsClient::Devices& devices) {
    ActionMap& changed = require(map);
    core::ContractError::asInvalidResult([&] { changed.setDevices(toDevices(devices)); });
}

ActionMapsClient::Devices ActionMapsService::getDevices(HaylenHandle map) {
    const ActionMap::Devices& devices = require(map).getDevices();
    const bool one = devices.gamepads == ActionMap::Devices::Gamepads::One;
    return {
        .keyboard = devices.keyboard,
        .mouse = devices.mouse,
        .gamepads = core::ContractEnums::convert<ActionMapsClient::Gamepads>(devices.gamepads, "gamepads of an action map"),
        .gamepad = one ? static_cast<std::uint32_t>(devices.gamepad + 1) : 0,
        .virtualControls = devices.virtualControls,
        .virtualPrefix = devices.virtualPrefix,
        .next = nullptr,
    };
}

void ActionMapsService::load(HaylenHandle map, const core::Variant& document) {
    ActionMap& changed = require(map);
    core::ContractError::asInvalidResult([&] { changed.load(core::VariantJson::toJson(document)); });
}

void ActionMapsService::loadFile(HaylenHandle map, std::string_view path) {
    ActionMap& changed = require(map);
    const auto document = engine->getAssets().load<std::shared_ptr<const core::Json>>("json", path);
    core::ContractError::asInvalidResult([&] { changed.load(*document); });
}

const core::Variant& ActionMapsService::save(HaylenHandle map) {
    answer = core::VariantJson::fromJson(require(map).save());
    return answer;
}

void ActionMapsService::define(HaylenHandle map, const core::Variant& action) {
    ActionMap& changed = require(map);
    core::ContractError::asInvalidResult([&] { changed.define(ActionMap::Action::fromJson(core::VariantJson::toJson(action))); });
}

const core::Variant& ActionMapsService::getDefinition(HaylenHandle map, std::string_view action) {
    const ActionMap::Action* found = require(map).findAction(action);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The action map has no action \"{}\".", action));
    }

    answer = core::VariantJson::fromJson(found->toJson());
    return answer;
}

void ActionMapsService::remove(HaylenHandle map, std::string_view action) {
    require(map).remove(action);
}

void ActionMapsService::clear(HaylenHandle map) {
    require(map).clear();
}

void ActionMapsService::getNames(HaylenHandle map, HaylenSink names) {
    for (const std::string& name : require(map).getNames()) {
        const HaylenInputActionMapsName written = ActionMapsClient::Name::toC({.action = name, .next = nullptr});
        names.write(names.user, &written);
    }
}

void ActionMapsService::setContext(HaylenHandle map, const ActionMapsClient::Context& context) {
    ActionMap& changed = require(map);
    core::ContractError::asInvalidResult([&] { changed.setContext({.name = std::string(context.name), .priority = context.priority, .enabled = context.enabled}); });
}

void ActionMapsService::removeContext(HaylenHandle map, std::string_view name) {
    ActionMap& changed = require(map);
    core::ContractError::asInvalidResult([&] { changed.removeContext(name); });
}

void ActionMapsService::getContexts(HaylenHandle map, HaylenSink contexts) {
    const ActionMap& found = require(map);
    for (std::size_t index = 0; index < found.getContexts().size(); ++index) {
        const ActionMap::Context& context = found.getContexts()[index];
        const HaylenInputActionMapsContext written = ActionMapsClient::Context::toC({.name = context.name, .priority = context.priority, .enabled = context.enabled, .next = nullptr});
        contexts.write(contexts.user, &written);
    }
}

void ActionMapsService::setDirections(HaylenHandle map, const ActionMapsClient::Directions& directions) {
    ActionMap& changed = require(map);
    if (directions.back.empty() && directions.forward.empty()) {
        changed.setDirections(std::nullopt);
        return;
    }

    core::ContractError::asInvalidResult([&] { changed.setDirections(ActionMap::Directions{.back = std::string(directions.back), .forward = std::string(directions.forward)}); });
}

ActionMapsClient::Directions ActionMapsService::getDirections(HaylenHandle map) {
    const std::optional<ActionMap::Directions>& directions = require(map).getDirections();
    if (!directions) {
        return {};
    }

    return {.back = directions->back, .forward = directions->forward, .next = nullptr};
}

void ActionMapsService::setFacing(HaylenHandle map, std::int32_t facing) {
    require(map).setFacing(facing);
}

std::int32_t ActionMapsService::getFacing(HaylenHandle map) {
    return require(map).getFacing();
}

void ActionMapsService::freeze(HaylenHandle map) {
    require(map).setFrozen(true);
}

void ActionMapsService::thaw(HaylenHandle map) {
    require(map).setFrozen(false);
}

bool ActionMapsService::isFrozen(HaylenHandle map) {
    return require(map).isFrozen();
}

void ActionMapsService::setPressThreshold(HaylenHandle map, float threshold) {
    ActionMap& changed = require(map);
    core::ContractError::asInvalidResult([&] { changed.setPressThreshold(threshold); });
}

float ActionMapsService::getPressThreshold(HaylenHandle map) {
    return require(map).getPressThreshold();
}

ActionMapsClient::State ActionMapsService::getAction(HaylenHandle map, std::string_view action) {
    return toState(require(map).read(action));
}

void ActionMapsService::readActions(HaylenHandle map, HaylenSink states) {
    const ActionMap& found = require(map);
    for (std::size_t index = 0; index < found.size(); ++index) {
        const HaylenInputActionMapsState written = ActionMapsClient::State::toC(toState(found.readAt(index)));
        states.write(states.user, &written);
    }
}

std::uint32_t ActionMapsService::readStepButtons(HaylenHandle map, std::span<const HaylenString> actions) {
    if (actions.size() > kMaxButtons) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("At most {} actions fit in the number of a step, and the list names {}.", kMaxButtons, actions.size()));
    }

    const ActionMap& found = require(map);
    std::uint32_t buttons = 0;
    for (std::size_t index = 0; index < actions.size(); ++index) {
        if (found.isStepDown(core::ContractValues::fromC(actions[index]))) {
            buttons |= 1U << index;
        }
    }

    return buttons;
}

bool ActionMapsService::consumePress(HaylenHandle map, std::string_view action) {
    return require(map).consumePress(action);
}

void ActionMapsService::play(HaylenHandle map, HaylenHandle playback, std::uint32_t player) {
    ActionMap& played = require(map);
    const std::shared_ptr<Playback>& found = playbacks.require(playback);
    played.play(found, RecordingsService::toPlayer(found->getRecording(), player));
}

void ActionMapsService::stop(HaylenHandle map) {
    require(map).stop();
}

// The service holds the callback before anything can fail, so a refused listener is released too.
void ActionMapsService::listen(HaylenHandle map, ActionEvent event, HaylenCallback heard, HaylenOwner owner) {
    core::ContractCallback callback(heard);
    if (!callback.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A listener of an action map needs a callback.");
    }

    ActionMap& found = require(map);
    const auto kind = core::ContractEnums::convert<ActionEvent>(event, "event of an action map");
    core::LifetimesService& lifetimes = engine->getKernel().getLifetimes();
    const core::Lifetime lifetime = lifetimes.toLifetime(owner);
    const std::shared_ptr<core::ContractCallback> held = lifetimes.releaseOnEnd(owner, std::move(callback));
    // clang-format off
    static_cast<void>(found.on(kind, [held, map](const ActionMap::Edge& edge) {
        const HaylenInputActionMapsEdge arguments = ActionMapsClient::Edge::toC({.map = map, .event = edge.event, .action = edge.action, .value = edge.value, .vector = edge.vector, .next = nullptr});
        held->invoke(arguments.header);
    }, lifetime));
    // clang-format on
}

ActionMap& ActionMapsService::require(HaylenHandle map) const {
    if (map == 0) {
        return *maps.getDefault();
    }

    const std::shared_ptr<ActionMap>* found = entries.find(map);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The action map {} was released or its owner ended.", map));
    }

    return **found;
}

// The gamepads of the contract count from 1, so a map of one gamepad without its number is refused.
ActionMap::Devices ActionMapsService::toDevices(const ActionMapsClient::Devices& devices) {
    const auto gamepads = core::ContractEnums::convert<ActionMap::Devices::Gamepads>(devices.gamepads, "gamepads of an action map");
    const bool one = gamepads == ActionMap::Devices::Gamepads::One;
    if (one && devices.gamepad == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An action map of one gamepad needs its number in \"gamepad\", from 1.");
    }

    return {
        .keyboard = devices.keyboard,
        .mouse = devices.mouse,
        .gamepads = gamepads,
        .gamepad = one ? devices.gamepad - 1 : 0,
        .virtualControls = devices.virtualControls,
        .virtualPrefix = std::string(devices.virtualPrefix),
    };
}

ActionMapsClient::State ActionMapsService::toState(const ActionMap::Reading& reading) noexcept {
    return {
        .action = reading.action,
        .down = reading.down,
        .pressed = reading.pressed,
        .released = reading.released,
        .value = reading.value,
        .vector = reading.vector,
        .stepDown = reading.stepDown,
        .stepPressed = reading.stepPressed,
        .stepReleased = reading.stepReleased,
        .next = nullptr,
    };
}

} // namespace haylen::input
