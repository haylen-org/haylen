#include "haylen/input/VirtualInput.hpp"

#include <utility>

namespace haylen::input {

template <typename Value> Value& VirtualInput::findOrAdd(std::unordered_map<std::string, Value, NameHash, std::equal_to<>>& controls, std::string_view name) {
    const auto found = controls.find(name);
    return found != controls.end() ? found->second : controls.emplace(name, Value{}).first->second;
}

void VirtualInput::setButton(std::string_view name, bool down) {
    Button& button = findOrAdd(buttons, name);
    if (std::exchange(button.down, down) == down) {
        return;
    }

    (down ? button.nextPressed : button.nextReleased) = true;
}

void VirtualInput::setStick(std::string_view name, math::Vec2 value) {
    findOrAdd(sticks, name) = value.clampedLength(1.0F);
}

void VirtualInput::clear() noexcept {
    buttons.clear();
    sticks.clear();
}

void VirtualInput::beginFrame() noexcept {
    for (auto& [name, button] : buttons) {
        button.pressed = std::exchange(button.nextPressed, false);
        button.released = std::exchange(button.nextReleased, false);
    }
}

bool VirtualInput::isButtonDown(std::string_view name) const noexcept {
    const auto found = buttons.find(name);
    return found != buttons.end() && found->second.down;
}

bool VirtualInput::isButtonPressed(std::string_view name) const noexcept {
    const auto found = buttons.find(name);
    return found != buttons.end() && found->second.pressed;
}

bool VirtualInput::isButtonReleased(std::string_view name) const noexcept {
    const auto found = buttons.find(name);
    return found != buttons.end() && found->second.released;
}

math::Vec2 VirtualInput::getStick(std::string_view name) const noexcept {
    const auto found = sticks.find(name);
    return found == sticks.end() ? math::Vec2{} : found->second;
}

} // namespace haylen::input
