#include "haylen/ui/input/KeyState.hpp"

#include <algorithm>
#include <cmath>

namespace haylen::ui {

std::size_t KeyState::indexOf(input::Key key) noexcept {
    return static_cast<std::size_t>(key);
}

bool KeyState::isModifier(input::Key key) noexcept {
    return key >= input::Key::LeftShift && key <= input::Key::RightSuper;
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

void KeyState::handleKey(const KeyEvent& event) {
    modifiers = event.modifiers;
    heardModifiers = event.modifiers;
    const std::size_t index = indexOf(event.key);
    if (index >= keys.size() || event.key == input::Key::Unknown) {
        return;
    }

    const bool down = event.down && !event.cancelled;
    if (event.repeat && down) {
        heardRepeated.set(index);
        return;
    }

    // A modifier goes down for the keys after it, so it takes no frame of its own.
    if (down && !heardDown.test(index)) {
        if (isModifier(event.key)) {
            heardModifierKeys.set(index);
        } else {
            presses.push_back({.key = index, .modifiers = event.modifiers});
        }
    }

    heardDown.set(index, down);
}

std::bitset<NavigationInput::kActionCount> KeyState::resolvePresses(const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& up) {
    std::bitset<NavigationInput::kActionCount> heard;
    for (std::size_t press = resolvedPresses; press < presses.size(); ++press) {
        for (std::size_t index = 0; index < actions.size(); ++index) {
            const auto action = static_cast<NavigationInput::Action>(index);
            if (navigation.isPressed(action) && !up.test(index) && isBound(navigation, action, presses[press].key)) {
                presses[press].actions.set(index);
            }
        }

        heard |= presses[press].actions;
    }

    return heard;
}

KeyState::Press KeyState::takePress() {
    if (presses.empty()) {
        return {.modifiers = heardModifiers};
    }

    const Press taken = presses.front();
    presses.erase(presses.begin());
    return taken;
}

void KeyState::beginFrame(float seconds, const NavigationInput& navigation, const std::bitset<NavigationInput::kActionCount>& up) {
    const std::bitset<NavigationInput::kActionCount> heard = resolvePresses(navigation, up);
    const Press taken = takePress();
    modifiers = taken.modifiers;
    resolvedPresses = presses.size();
    std::bitset<NavigationInput::kActionCount> waiting;
    for (const Press& press : presses) {
        waiting |= press.actions;
    }

    for (std::size_t index = 0; index < keys.size(); ++index) {
        Hold& key = keys[index];
        const float held = key.down ? key.seconds + seconds : 0.0F;
        const bool timedRepeat = !repeatsFromSystem && key.down && heardDown.test(index) && crossesRepeat(key.seconds, held, kKeyRepeatDelay, kKeyRepeatRate);
        key.pressed = taken.key == index || heardModifierKeys.test(index);
        key.repeated = key.pressed || heardRepeated.test(index) || timedRepeat;
        key.down = heardDown.test(index);
        key.seconds = key.pressed ? 0.0F : held;
    }

    heardRepeated.reset();
    heardModifierKeys.reset();
    for (std::size_t index = 0; index < actions.size(); ++index) {
        Hold& action = actions[index];
        const auto name = static_cast<NavigationInput::Action>(index);

        // The navigation input tells every press between two frames at once, so an action whose press of a key waits stays up until the frame of that press.
        const bool down = ((navigation.isDown(name) && !waiting.test(index)) || taken.actions.test(index)) && !up.test(index);
        const bool pressedElsewhere = navigation.isPressed(name) && !heard.test(index);
        action.pressed = down && (!action.down || pressedElsewhere || taken.actions.test(index));
        action.released = action.down && !up.test(index) && (!down || action.pressed);
        const float held = down && !action.pressed ? action.seconds + seconds : 0.0F;
        const Hold* key = down ? findKey(navigation, name) : nullptr;
        const bool repeats = key != nullptr ? key->repeated : crossesRepeat(action.seconds, held, kNavigationRepeatDelay, kNavigationRepeatRate);
        action.repeated = action.pressed || (down && repeats);
        action.down = down;
        action.seconds = held;
    }
}

bool KeyState::isBound(const NavigationInput& navigation, NavigationInput::Action action, std::size_t key) {
    return std::ranges::any_of(navigation.getBindings(action), [key](const input::ActionMap::Binding& binding) { return binding.source == input::ActionMap::Binding::Source::Key && indexOf(binding.key) == key; });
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
    presses.clear();
    resolvedPresses = 0;
    heardRepeated.reset();
    heardModifierKeys.reset();
    modifiers = {};
    heardModifiers = {};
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
