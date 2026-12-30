#pragma once

#include <array>
#include <exception>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/GamepadMotion.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Gamepads.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PlayerInput.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"
#include "input/ActionMapsService.hpp"
#include "input/ActionSourcesService.hpp"
#include "input/DevicesService.hpp"
#include "input/FiltersService.hpp"
#include "input/GamepadMappingsService.hpp"
#include "input/GlyphSetsService.hpp"
#include "input/PlaybacksService.hpp"
#include "input/RecognizersService.hpp"
#include "input/RecordingsService.hpp"
#include "input/SettingsService.hpp"
#include "input/TouchResampler.hpp"
#include "input/TriggersService.hpp"
#include "input/UsersService.hpp"
#include "input/VirtualGamepadsService.hpp"

namespace haylen::platform {
class TextInput;
} // namespace haylen::platform

namespace haylen::input {

// The built-in plugin `haylen.input`, which owns the input of the player of an engine: the state of the keys, the mouse, the touches, the gamepads of the platform with the virtual gamepads that plugins add through `haylen.input.VirtualGamepads` and their rumbles, the devices that plugins add through `haylen.input.Devices`, the filters that plugins add through `haylen.input.Filters`, the listeners of the input, the recognizers of gestures that plugins and the plugin `haylen.input.gestures` add through `haylen.input.Recognizers`, the settings that plugins change through `haylen.input.Settings`, the sets of the glyphs of the controls that plugins add through `haylen.input.GlyphSets`, the mappings of the labels of gamepads that plugins add through `haylen.input.GamepadMappings`, the action maps, which plugins reach through `haylen.input.ActionMaps`, the recordings and playbacks of plugins, with the triggers and the sources of actions that plugins add through `haylen.input.Triggers` and `haylen.input.ActionSources`, the users that pair with their own devices, which plugins reach through `haylen.input.Users`, the virtual controls, the emulation of the mouse and the fingers, the text field that the app draws and the motion sensors of the gamepads. The engine hands it every event of the window as it arrives, which the filters hear first, and in the stage `haylen.stage.input`, before the hooks of the other plugins, it hands the input of the player to its listeners, reads the gamepads of `haylen.platform.Gamepads` and the devices and the sources of actions of plugins and updates the actions and the gestures, while it asks for the frames of an app that redraws on change as long as something is held. What is held lets go and the gamepads stop rumbling when the window loses the focus, the app leaves the foreground or its GPU device is lost, before the app hears it. C++ reaches each part as the service of its class, such as `input::Input`, and the engine reaches the plugin as `input::PlayerInput`.
class InputPlugin final : public core::Plugin, public PlayerInput {
  public:
    explicit InputPlugin(platform::TextInput& textInput) : appTextField(textInput) {}

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // The scroll speed of the app scales the events, and the emulation of the mouse and the fingers may turn one into several.
    [[nodiscard]] std::span<const platform::Event> convert(const platform::Event& event) override;

    // The moves of the fingers go on where the fingers are at the time of the frame.
    [[nodiscard]] std::span<const platform::Event> takeWaiting(std::uint64_t refreshTime) override;

    // The filters hear input of the player first, and what they leave updates the state of the input at once and reaches the listeners in the next stage `haylen.stage.input`.
    void receive(const platform::Event& event) override;

    void endFrame() override;

    void takeInput(core::Engine& engine, const core::Plugin::StageContext& context);
    void beginStep(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    static void report(core::Engine& engine, const std::vector<std::exception_ptr>& failures);
    [[nodiscard]] std::span<const platform::Event> emulate(std::span<const platform::Event> events);
    void deliverInput(core::Engine& engine);
    void readGamepads(core::Engine& engine);
    void publishGamepadChanges(core::Engine& engine);
    void leaveInput();
    void loseInput();

    // The bindings of the default action map are the section `input` of the settings of the storage, under `input.actions`.
    [[nodiscard]] core::Json captureActions(core::Json stored) const;
    void applyActions(const core::Json& stored);

    core::Engine* engine = nullptr;
    input::Input input;
    input::ActionMaps actions;
    input::VirtualInput virtualInput;
    TouchResampler touchResampler;
    input::PointerEmulation pointerEmulation{input};
    input::AppTextField appTextField;
    input::GamepadMotion gamepadMotion;
    HaylenObject viewportObject{};
    HaylenObject gamepadsObject{};
    HaylenObject sectionsObject{};
    std::optional<storage::JsonSettingsSection> settings;
    DevicesService devices{input};
    FiltersService filters{input.getFilters()};
    RecognizersService recognizers{input.getRecognizers()};
    GlyphSetsService glyphSets{input};
    GamepadMappingsService gamepadMappings{input.getGamepadMappings()};
    TriggersService triggers{input.getTriggers()};
    ActionSourcesService actionSources{input.getActionSources()};
    UsersService users{actions, input};
    RecordingsService recordings;
    PlaybacksService playbacks{recordings};
    ActionMapsService actionMaps{actions, playbacks};
    input::Gamepads gamepads;
    VirtualGamepadsService virtualGamepads{gamepads};
    SettingsService inputSettings{input, pointerEmulation};

    // The event that the last conversion scaled, which the events it returned may point at until the next one.
    platform::Event scaled{};

    // The events of the last conversion of several events.
    std::vector<platform::Event> converted;

    // The input of the player that arrived since the last stage, and the input that the stage hands to the listeners, which a listener may add to.
    std::vector<platform::Event> queuedInput;
    std::vector<platform::Event> deliveredInput;

    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepadStates{};

    // Whether the gamepads were read since the engine started or its GPU device was lost, before which their buttons that are down began outside what the app plays.
    bool gamepadsRead = false;

    // The gamepads as the app last heard of them, so every change is published once. A connected gamepad keeps its name here so its disconnection can report it.
    std::array<std::optional<std::string>, input::Input::kMaxGamepads> gamepadNames;
};

} // namespace haylen::input
