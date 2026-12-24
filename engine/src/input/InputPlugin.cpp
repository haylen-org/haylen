#include "input/InputPlugin.hpp"

#include <cstddef>
#include <exception>
#include <optional>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FailureList.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMapsClient.hpp"
#include "haylen/input/ActionSourcesClient.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/input/FiltersClient.hpp"
#include "haylen/input/GamepadMappingsClient.hpp"
#include "haylen/input/GlyphSetsClient.hpp"
#include "haylen/input/PlaybacksClient.hpp"
#include "haylen/input/RecognizersClient.hpp"
#include "haylen/input/RecordingsClient.hpp"
#include "haylen/input/SettingsClient.hpp"
#include "haylen/input/TriggersClient.hpp"
#include "haylen/input/UsersClient.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/platform/GamepadsClient.hpp"
#include "haylen/storage/SettingsSectionsClient.hpp"

namespace haylen::input {

void InputPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.input");
    definition.setName("Input");
    definition.provide<PlayerInput>(*this);
    definition.provide(input);
    definition.provide(actions);
    definition.provide(virtualInput);
    definition.provide(pointerEmulation);
    definition.provide(appTextField);
    definition.provide(gamepadMotion);
    definition.provide(gamepads);
    definition.provide(input::DevicesClient::kName, devices.getObject());
    definition.provide(input::FiltersClient::kName, filters.getObject());
    definition.provide(input::RecognizersClient::kName, recognizers.getObject());
    definition.provide(input::GlyphSetsClient::kName, glyphSets.getObject());
    definition.provide(input::GamepadMappingsClient::kName, gamepadMappings.getObject());
    definition.provide(input::TriggersClient::kName, triggers.getObject());
    definition.provide(input::ActionSourcesClient::kName, actionSources.getObject());
    definition.provide(input::UsersClient::kName, users.getObject());
    definition.provide(input::ActionMapsClient::kName, actionMaps.getObject());
    definition.provide(input::RecordingsClient::kName, recordings.getObject());
    definition.provide(input::PlaybacksClient::kName, playbacks.getObject());
    definition.provide(input::VirtualGamepadsClient::kName, virtualGamepads.getObject());
    definition.provide(input::SettingsClient::kName, inputSettings.getObject());
    definition.require(graphics::Viewport::kService, viewportObject);
    definition.require(platform::GamepadsClient::kName, gamepadsObject, core::PluginDefinition::Need::Optional);
    definition.require(storage::SettingsSectionsClient::kName, sectionsObject, core::PluginDefinition::Need::Optional);
    definition.hook<&InputPlugin::takeInput>(core::Stages::kInput);
    definition.hook<&InputPlugin::beginStep>(core::Stages::kFixedUpdate);
}

// The input follows the input section of `haylen.json` before any other plugin starts. What is held lets go before the app hears that the window lost the focus or that the app left the foreground, so nothing stays pressed while the app is away.
void InputPlugin::start(core::Engine& owner) {
    engine = &owner;
    devices.start(owner.getKernel().getLifetimes());
    virtualGamepads.start(owner.getKernel().getLifetimes());
    filters.start(owner);
    recognizers.start(owner);
    glyphSets.start(owner);
    gamepadMappings.start(owner);
    triggers.start(owner);
    actionSources.start(owner);
    users.start(owner);
    actionMaps.start(owner);
    recordings.start(owner);
    playbacks.start(owner);
    inputSettings.start(owner);
    const core::TypesClient types(owner.findObject(core::Names::intern(core::TypesClient::kName)));
    actions.getUsers().start(types, core::EventsClient(owner.findObject(core::Names::intern(core::EventsClient::kName))));
    const core::AppConfig::Input& config = owner.getConfig().input;
    pointerEmulation.setMouseAsTouch(config.mouseAsTouch);
    pointerEmulation.setTouchAsMouse(config.touchAsMouse);
    input.setScrollSpeed(config.scrollSpeed);
    gamepadMotion.setGamepads(platform::GamepadsClient(gamepadsObject));
    gamepads.setPlatform(platform::GamepadsClient(gamepadsObject));

    core::EventBus& events = owner.getEvents();
    const core::EventBus::Options first{.channel = {}, .priority = core::EventBus::kBeforeApp, .once = false, .owner = getLifetime(), .filter = {}};
    events.on<core::Engine::WindowFocusLost>([this](const core::Engine::WindowFocusLost&, core::EventBus::Event&) { leaveInput(); }, first);
    events.on<core::Engine::AppInactive>([this](const core::Engine::AppInactive&, core::EventBus::Event&) { leaveInput(); }, first);
    events.on<core::Engine::AppBackground>([this](const core::Engine::AppBackground&, core::EventBus::Event&) { leaveInput(); }, first);

    // An app that lost its GPU device hears no input until the next one, so what is held lets go too, the buttons of the gamepads that are down then stay hidden until they are released, and the native field takes the text of the app again.
    owner.getGraphics().follow({.released = [this](gpu::Device&) { loseInput(); }, .refill = [this] { appTextField.publishAgain(); }}, getLifetime());

    const storage::SettingsSectionsClient sections(sectionsObject);
    if (sections.isPresent()) {
        settings.emplace("input", [this](core::Json stored) { return captureActions(std::move(stored)); }, [this](const core::Json& stored) { applyActions(stored); });
        settings->add(sections);
    }
}

core::Json InputPlugin::captureActions(core::Json stored) const {
    stored["actions"] = actions.getDefault()->save();
    return stored;
}

// A stored action map replaces the current one.
void InputPlugin::applyActions(const core::Json& stored) {
    const core::Json map = storage::JsonSettingsSection::readField(stored, "input", "actions", core::Json::value_t::object);
    if (!map.is_null()) {
        actions.getDefault()->load(map);
    }
}

// The listeners, filters, recognizers and sets of glyphs hold values of the scripts of the app, which they let go of before the plugin that runs the scripts closes their runtime, as the virtual gamepads do, and the sensors and the motors of the gamepads stop with the app.
void InputPlugin::stop(core::Engine&) {
    gamepads.stopRumbles();
    gamepads.clear();
    input.removeAll();
    actions.removeListeners();
    recognizers.stop();
    actionMaps.stop();
    playbacks.stop();
    recordings.stop();
    gamepadMotion.clear();
    if (settings) {
        settings->remove();
        settings.reset();
    }

    core::FailureList failures;
    failures.add(gamepads.takeFailures());
    failures.raise();
}

// The scroll speed of the app scales every scroll.
std::span<const platform::Event> InputPlugin::convert(const platform::Event& event) {
    scaled = event;
    scaled.scroll *= input.getScrollSpeed();
    return pointerEmulation.convert(scaled, engine->getService<graphics::Viewport>());
}

// A filter that fails lets the input pass, and its failure shows on the error screen once the input went on.
void InputPlugin::receive(const platform::Event& event) {
    const graphics::Viewport& viewport = engine->getService<graphics::Viewport>();
    if (!event.isInput()) {
        input.handleEvent(event, viewport);
        return;
    }

    const platform::Event* passed = input.getFilters().apply(event);
    if (passed != nullptr) {
        input.handleEvent(*passed, viewport);
        queuedInput.push_back(*passed);
    }

    report(*engine, input.getFilters().takeFailures());
}

void InputPlugin::report(core::Engine& owner, const std::vector<std::exception_ptr>& failures) {
    for (const std::exception_ptr& failure : failures) {
        owner.runReporting([&failure] { std::rethrow_exception(failure); });
    }
}

void InputPlugin::endFrame() {
    input.endFrame();
}

// The input of the player reaches the listeners in the order it arrived, and the gamepads, the devices and the sources of actions of plugins, the action maps, whose listeners then hear their presses and releases, and the gestures, which the listeners of plugins then hear, update after it, before the users hear of the gamepads that left or came back. Whatever is held asks an app that redraws on change for the frame.
void InputPlugin::takeInput(core::Engine& owner, const core::Plugin::StageContext&) {
    deliverInput(owner);
    readGamepads(owner);
    devices.update();
    actionSources.read();

    const core::SceneManager* scenes = owner.findService<core::SceneManager>();
    const bool blocked = owner.isHalted() || (scenes != nullptr && scenes->isInputBlocked());
    const auto delta = static_cast<float>(owner.getClock().getUnscaledDelta());
    input.advance(delta);
    actions.update(input, virtualInput, blocked);
    report(owner, actions.notify());
    input.getRecognizers().update(input);
    report(owner, input.getRecognizers().takeFailures());
    report(owner, recognizers.notify());

    publishGamepadChanges(owner);
    actions.getUsers().update(input);

    if (input.isActive()) {
        owner.getFrames().requestFrame(getLifetime());
    }
}

void InputPlugin::beginStep(core::Engine&, const core::Plugin::StageContext& context) {
    actions.beginStep(context.step);
}

// Every input reaches the listeners also when a listener of an earlier one failed.
void InputPlugin::deliverInput(core::Engine& owner) {
    std::swap(queuedInput, deliveredInput);
    for (const platform::Event& event : deliveredInput) {
        try {
            deliver(event, owner.getFrames().getTime());
        } catch (const std::exception& exception) {
            owner.reportError(exception);
        }
    }

    deliveredInput.clear();
}

// The text field that the app draws takes its edits first, and an undo or a redo of the history that it keeps reaches the listeners as the edit that it makes.
void InputPlugin::deliver(const platform::Event& event, double time) {
    if (event.type == platform::Event::Type::TextEdited) {
        appTextField.receive(event.textEdit, time);
    }

    if (event.type != platform::Event::Type::TextAction || !appTextField.isStep(event.textEdit.field, event.textAction)) {
        input.dispatch(event);
        return;
    }

    std::optional<platform::TextInput::Edit> step = appTextField.travel(event.textAction);
    if (!step) {
        return;
    }

    platform::Event edited = event;
    edited.type = platform::Event::Type::TextEdited;
    edited.textEdit = std::move(*step);
    input.dispatch(edited);
}

// A gamepad that failed to stop its motors as the app left tells the error screen once the input goes on. The sensors run only while the app is in the foreground. The buttons that are already down when an engine first reads the gamepads, such as the ones that ended the hold of a launched app, or reads them again after a lost GPU device, stay hidden from the app until they are released. A gamepad that a mapping of a plugin or the app names takes its labels from the mapping, before the labels that its system reports.
void InputPlugin::readGamepads(core::Engine& owner) {
    report(owner, gamepads.takeFailures());

    gamepadMotion.update(owner.getAppState() != core::Engine::AppState::Background);
    gamepads.update(gamepadStates);
    for (input::GamepadState& state : gamepadStates) {
        if (const std::optional<input::GamepadLabels> labels = input.getGamepadMappings().find(state.vendor, state.product)) {
            state.labels = *labels;
        }
    }

    input.updateGamepads(gamepadStates);
    if (!std::exchange(gamepadsRead, true)) {
        input.hideHeldButtons();
    }
}

// Gamepads count from one in the event, as `haylen.input` counts them, and the gamepads of the start are announced in the first frame.
void InputPlugin::publishGamepadChanges(core::Engine& owner) {
    core::EventBus& events = owner.getEvents();
    for (std::size_t index = 0; index < gamepadStates.size(); ++index) {
        const input::GamepadState& gamepad = gamepadStates[index];
        std::optional<std::string>& known = gamepadNames[index];
        if (gamepad.connected == known.has_value()) {
            continue;
        }

        const int number = static_cast<int>(index) + 1;
        if (gamepad.connected) {
            known = gamepad.name;
            events.emit(core::Engine::GamepadConnected{.gamepad = number, .name = gamepad.name});
            continue;
        }

        const std::string name = std::move(*known);
        known.reset();
        events.emit(core::Engine::GamepadDisconnected{.gamepad = number, .name = name});
    }
}

// What is held lets go and the gamepads stop rumbling while the app is away.
void InputPlugin::leaveInput() {
    gamepads.stopRumbles();
    input.releaseAll();
    input.getFilters().releaseAll();
    pointerEmulation.releaseAll();
    input.getRecognizers().cancel();
    virtualInput.clear();
}

void InputPlugin::loseInput() {
    leaveInput();
    gamepadsRead = false;
}

} // namespace haylen::input
