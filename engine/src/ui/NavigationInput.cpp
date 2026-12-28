#include "haylen/ui/NavigationInput.hpp"

#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

#include "haylen/core/Json.hpp"

namespace haylen::ui {

NavigationInput::NavigationInput() {
    const core::Json document = {{"actions",
                                  {
                                      {{"name", "uiAccept"}, {"type", "button"}, {"bindings", {"key:enter", "key:keypadEnter", "key:space", "button:south"}}},
                                      {{"name", "uiCancel"}, {"type", "button"}, {"bindings", {"key:escape", "button:east"}}},
                                      {{"name", "uiLeft"}, {"type", "button"}, {"bindings", {"key:left", "button:dpadLeft", "axis:leftX-"}}},
                                      {{"name", "uiRight"}, {"type", "button"}, {"bindings", {"key:right", "button:dpadRight", "axis:leftX+"}}},
                                      {{"name", "uiUp"}, {"type", "button"}, {"bindings", {"key:up", "button:dpadUp", "axis:leftY-"}}},
                                      {{"name", "uiDown"}, {"type", "button"}, {"bindings", {"key:down", "button:dpadDown", "axis:leftY+"}}},
                                      {{"name", "uiMenu"}, {"type", "button"}, {"bindings", {"key:menu", "button:north"}}},
                                      {{"name", "uiFocus"}, {"type", "button"}, {"bindings", {"button:back"}}},
                                      {{"name", "uiPagePrevious"}, {"type", "button"}, {"bindings", {"key:pageUp", "button:leftShoulder"}}},
                                      {{"name", "uiPageNext"}, {"type", "button"}, {"bindings", {"key:pageDown", "button:rightShoulder"}}},
                                      {{"name", "uiFirst"}, {"type", "button"}, {"bindings", {"key:home"}}},
                                      {{"name", "uiLast"}, {"type", "button"}, {"bindings", {"key:end"}}},
                                  }}};

    defaults.load(document);
    resolved.load(document);
}

void NavigationInput::update(const input::ActionMap& actions, const input::Input& devices, const input::VirtualInput& virtualInput, const std::bitset<input::Controls::kKeyCount>& taken, bool blocked, bool playing) {
    for (const std::string_view name : ActionNames::kNames | std::views::keys) {
        const input::ActionMap::Action* remapped = actions.findAction(name);
        const input::ActionMap::Action& wanted = remapped != nullptr ? *remapped : *defaults.findAction(name);
        if (*resolved.findAction(name) != wanted) {
            resolved.define(wanted);
        }
    }

    // The UI hears the gamepads that the default map of the app reads, so a game that gives the menus to one player hands them the gamepad of that player alone.
    const input::ActionMap::Devices& app = actions.getDevices();
    if (resolved.getDevices().gamepads != app.gamepads || resolved.getDevices().gamepad != app.gamepad) {
        input::ActionMap::Devices heard = resolved.getDevices();
        heard.gamepads = app.gamepads;
        heard.gamepad = app.gamepad;
        resolved.setDevices(std::move(heard));
    }

    // A key that a node of a GUI took, such as enter on a node that lists it in its keys, presses no action of the UI while it is down.
    resolved.setCapture({.keys = taken});
    resolved.update(devices, virtualInput, blocked);

    // A stick that leans past the threshold along both axes moves the focus along the axis it leans the most, the way a directional pad presses one direction, while two directions of the same strength, such as two buttons of a pad, both stay down.
    const float horizontal = std::max(resolved.getValue(ActionNames::name(Action::Left)), resolved.getValue(ActionNames::name(Action::Right)));
    const float vertical = std::max(resolved.getValue(ActionNames::name(Action::Up)), resolved.getValue(ActionNames::name(Action::Down)));
    for (const auto& [name, action] : ActionNames::kNames) {
        const auto index = static_cast<std::size_t>(action);
        const bool sideways = action == Action::Left || action == Action::Right;
        const bool upright = action == Action::Up || action == Action::Down;
        const bool weaker = (sideways && vertical > horizontal) || (upright && horizontal > vertical);
        const bool active = resolved.isDown(name) && !weaker;
        const bool fresh = resolved.isPressed(name);
        const bool begins = active && (fresh || !down[index]);
        const bool game = action != Action::Cancel && action != Action::Focus;
        held[index] = active && ((held[index] && !fresh) || (playing && game && begins));
        pressed[index] = begins && !held[index];
        down[index] = active && !held[index];
    }
}

const std::vector<input::ActionMap::Binding>& NavigationInput::getBindings(Action action) const {
    return resolved.findAction(ActionNames::name(action))->bindings;
}

} // namespace haylen::ui
