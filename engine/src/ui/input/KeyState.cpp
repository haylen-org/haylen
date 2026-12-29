#include "haylen/ui/input/KeyState.hpp"

#include <cmath>

namespace haylen::ui {

std::size_t KeyState::indexOf(input::Key key) noexcept {
    return static_cast<std::size_t>(key);
}

// The first repeat comes once the hold passes the delay, and every later one at each step of the rate after it.
bool KeyState::crossesRepeat(float before, float after, float delay, float rate) noexcept {
    if (after < delay) {
        return false;
    }

    if (before < delay) {
        return true;
    }

    return std::floor((after - delay) / rate) > std::floor((before - delay) / rate);
}

void KeyState::handleKey(const KeyEvent& event) noexcept {
    modifiers = event.modifiers;
    const std::size_t index = indexOf(event.key);
    if (index >= keys.size() || event.key == input::Key::Unknown) {
        return;
    }

    const bool down = event.down && !event.cancelled;
    if (event.repeat && down) {
        heardRepeated.set(index);
        return;
    }

    if (down && !heardDown.test(index)) {
        heardPressed.set(index);
    }

    heardDown.set(index, down);
}

void KeyState::beginFrame(float seconds, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& up) noexcept {
    for (std::size_t index = 0; index < keys.size(); ++index) {
        Hold& key = keys[index];
        const float held = key.down ? key.seconds + seconds : 0.0F;
        const bool timedRepeat = !repeatsFromSystem && key.down && heardDown.test(index) && crossesRepeat(key.seconds, held, kKeyRepeatDelay, kKeyRepeatRate);
        key.pressed = heardPressed.test(index);
        key.repeated = key.pressed || heardRepeated.test(index) || timedRepeat;
        key.down = heardDown.test(index);
        key.seconds = key.pressed ? 0.0F : held;
    }

    heardPressed.reset();
    heardRepeated.reset();
    for (std::size_t index = 0; index < actions.size(); ++index) {
        Hold& action = actions[index];
        const auto name = static_cast<NavigationInput::Action>(index);
        const bool down = navigation.isDown(name) && !up.test(index);
        action.pressed = down && (!action.down || navigation.isPressed(name));
        action.released = action.down && !up.test(index) && (!down || action.pressed);
        const float held = down && !action.pressed ? action.seconds + seconds : 0.0F;
        const Hold* key = down ? findKey(navigation, name) : nullptr;
        const bool repeats = key != nullptr ? key->repeated : crossesRepeat(action.seconds, held, kNavigationRepeatDelay, kNavigationRepeatRate);
        action.repeated = action.pressed || (down && repeats);
        action.down = down;
        action.seconds = held;
    }
}

const KeyState::Hold* KeyState::findKey(const NavigationInput& navigation, NavigationInput::Action action) const {
    for (const input::ActionMap::Binding& binding : navigation.getBindings(action)) {
        if (binding.source == input::ActionMap::Binding::Source::Key && isDown(binding.key)) {
            return &keys[indexOf(binding.key)];
        }
    }

    return nullptr;
}

void KeyState::clear() noexcept {
    keys.fill(Hold{});
    actions.fill(Hold{});
    heardDown.reset();
    heardPressed.reset();
    heardRepeated.reset();
    modifiers = {};
}

bool KeyState::isDown(input::Key key) const noexcept {
    const std::size_t index = indexOf(key);
    return index < keys.size() && keys[index].down;
}

bool KeyState::isPressed(input::Key key, bool repeat) const noexcept {
    const std::size_t index = indexOf(key);
    if (index >= keys.size()) {
        return false;
    }

    return repeat ? keys[index].repeated : keys[index].pressed;
}

bool KeyState::isDown(NavigationInput::Action action) const noexcept {
    return actions[static_cast<std::size_t>(action)].down;
}

bool KeyState::isPressed(NavigationInput::Action action, bool repeat) const noexcept {
    const Hold& hold = actions[static_cast<std::size_t>(action)];
    return repeat ? hold.repeated : hold.pressed;
}

bool KeyState::isReleased(NavigationInput::Action action) const noexcept {
    return actions[static_cast<std::size_t>(action)].released;
}

float KeyState::getHeldSeconds(NavigationInput::Action action) const noexcept {
    return actions[static_cast<std::size_t>(action)].seconds;
}

} // namespace haylen::ui
