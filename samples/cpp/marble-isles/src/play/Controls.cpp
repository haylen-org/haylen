#include "play/Controls.hpp"

#include <algorithm>

#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/GamepadStick.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/ui/Ui.hpp"

namespace marble {

using haylen::input::ActionMap;
using haylen::input::ActionMaps;
using haylen::input::GamepadStick;
using haylen::input::Input;
using haylen::input::MouseButton;
using haylen::math::Vec2;

void Controls::read() {
    const ActionMap& actions = *engine.getService<ActionMaps>().getDefault();
    const Vec2 steered = actions.read("roll").vector;
    const Vec2 dragged = readMouse();
    direction = steered.getLengthSquared() > dragged.getLengthSquared() ? steered : dragged;

    look = engine.getService<Input>().getGamepadStick(0, GamepadStick::Right).x;
    hop = actions.isPressed("hop");
    pause = actions.isPressed("pause");
}

Vec2 Controls::readMouse() {
    const Input& input = engine.getService<Input>();
    if (!input.isMouseDown(MouseButton::Left)) {
        held.reset();
        return {};
    }

    if (input.isMousePressed(MouseButton::Left) && !engine.getService<haylen::ui::Ui>().isUsingPointer()) {
        held = input.getMousePosition();
    }
    if (!held) {
        return {};
    }

    const Vec2 way = (input.getMousePosition() - *held) / kMouseReach;
    return way / std::max(way.getLength(), 1.0F);
}

} // namespace marble
