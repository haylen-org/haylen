#pragma once

#include <array>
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
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/storage/JsonSettingsSection.hpp"
#include "plugins/DevicesService.hpp"
#include "plugins/FiltersService.hpp"
#include "plugins/GlyphSetsService.hpp"
#include "plugins/RecognizersService.hpp"
#include "plugins/UsersService.hpp"

namespace haylen::platform {
class TextInput;
} // namespace haylen::platform

namespace haylen::plugins {

// The built-in plugin `haylen.input`, which owns the input of the player of an engine: the state of the keys, the mouse, the touches, the gamepads and the devices that plugins add through `haylen.input.Devices`, the filters that plugins add through `haylen.input.Filters`, the listeners of the input, the gestures with the recognizers that plugins add through `haylen.input.Recognizers`, the sets of the glyphs of the controls that plugins add through `haylen.input.GlyphSets`, the action maps, the users that pair with their own devices, which plugins reach through `haylen.input.Users`, the virtual controls, the emulation of the mouse and the fingers, the text field that the app draws and the motion sensors of the gamepads. The engine hands it every event of the window as it arrives, which the filters hear first, and in the stage `haylen.stage.input`, before the hooks of the other plugins, it hands the input of the player to its listeners, reads the gamepads of `haylen.platform.Gamepads` and the devices of plugins and updates the actions and the gestures, while it asks for the frames of an app that redraws on change as long as something is held. What is held lets go when the window loses the focus or the app leaves the foreground, before the app hears it. C++ reaches each part as the service of its class, such as `input::Input`.
class InputPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.input.PlayerInput";

    explicit InputPlugin(platform::TextInput& textInput) : appTextField(textInput) {}

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Turns an event of the window into the events the app takes, which the scroll speed of the app scales and the emulation of the mouse and the fingers may turn into several. The events last until the next call.
    [[nodiscard]] std::span<const platform::Event> convert(const platform::Event& event);

    // Takes an event of the window as it arrives. The filters hear input of the player first, and what they leave updates the state of the input at once and reaches the listeners in the next stage `haylen.stage.input`.
    void receive(const platform::Event& event);

    // Ends the presses, releases, scrolls and text of the frame, which the engine does at the end of every frame, also one that draws nothing.
    void endFrame();

    void takeInput(core::Engine& engine, const core::Plugin::StageContext& context);
    void beginStep(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    void deliverInput(core::Engine& engine);
    void readGamepads(core::Engine& engine);
    void publishGamepadChanges(core::Engine& engine);
    void addGestures();
    void releaseHeld();

    // The bindings of the default action map are the section `input` of the settings of the storage, under `input.actions`.
    [[nodiscard]] core::Json captureActions(core::Json stored) const;
    void applyActions(const core::Json& stored);

    core::Engine* engine = nullptr;
    input::Input input;
    input::GestureRecognizer gestures;
    input::ActionMaps actions;
    input::VirtualInput virtualInput;
    input::PointerEmulation pointerEmulation;
    input::AppTextField appTextField;
    input::GamepadMotion gamepadMotion;
    HaylenObject gamepadsObject{};
    HaylenObject sectionsObject{};
    std::optional<storage::JsonSettingsSection> settings;
    DevicesService devices{input};
    FiltersService filters{input.getFilters()};
    RecognizersService recognizers{input.getRecognizers()};
    GlyphSetsService glyphSets{input.getGlyphSets()};
    UsersService users{actions, input};

    // The event that the last conversion scaled, which the events it returned may point at until the next one.
    platform::Event scaled{};

    // The input of the player that arrived since the last stage, and the input that the stage hands to the listeners, which a listener may add to.
    std::vector<platform::Event> queuedInput;
    std::vector<platform::Event> deliveredInput;

    std::array<input::GamepadState, input::Input::kMaxGamepads> gamepads{};
    bool gamepadsRead = false;

    // The gamepads as the app last heard of them, so every change is published once. A connected gamepad keeps its name here so its disconnection can report it.
    std::array<std::optional<std::string>, input::Input::kMaxGamepads> gamepadNames;
};

} // namespace haylen::plugins
