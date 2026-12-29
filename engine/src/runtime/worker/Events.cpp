#include "runtime/worker/Events.hpp"

#include "haylen/math/Math.hpp"
#include "runtime/web/PageModifiers.hpp"
#include "runtime/worker/Keys.hpp"

namespace haylen::platform::worker {

std::optional<Event> Events::translateKey(std::string_view code, bool down, bool repeat, int modifiers) noexcept {
    const input::Key key = Keys::fromCode(code);
    if (key == input::Key::Unknown) {
        return std::nullopt;
    }

    return Event{.type = down ? Event::Type::KeyDown : Event::Type::KeyUp, .key = key, .repeat = repeat, .modifiers = platform::web::PageModifiers::read(modifiers)};
}

// Buttons beyond the five that the engine names, such as those of a mouse with many keys, reach the app as nothing.
std::optional<Event> Events::translateMouse(Mouse change, int button, math::Vec2 position, math::Vec2 movement, int modifiers, float density, bool rawMotion) noexcept {
    const math::Vec2 pixels{position.x * density, position.y * density};
    if (change == Mouse::Move) {
        const math::Vec2 rawDelta = rawMotion ? movement : math::Vec2{};
        return Event{.type = Event::Type::MouseMove, .modifiers = platform::web::PageModifiers::read(modifiers), .position = pixels, .delta = {movement.x * density, movement.y * density}, .rawDelta = rawDelta};
    }

    const std::optional<input::MouseButton> pressed = toMouseButton(button);
    if (!pressed) {
        return std::nullopt;
    }

    const Event::Type type = change == Mouse::Down ? Event::Type::MouseDown : Event::Type::MouseUp;
    return Event{.type = type, .modifiers = platform::web::PageModifiers::read(modifiers), .mouseButton = *pressed, .position = pixels};
}

Event Events::translateScroll(math::Vec2 value, bool precise, int modifiers) noexcept {
    return {.type = Event::Type::MouseScroll, .modifiers = platform::web::PageModifiers::read(modifiers), .scroll = value, .preciseScroll = precise};
}

std::optional<Event> Events::translateTouch(std::uint64_t id, Touches::Phase phase, math::Vec2 position, int modifiers, float density, const std::optional<Pen>& pen) {
    return touches.change(id, phase, {position.x * density, position.y * density}, platform::web::PageModifiers::read(modifiers), pen);
}

Event Events::translateHover(Hover change, math::Vec2 position, int modifiers, float density, const Pen& pen) noexcept {
    Event::Type type = Event::Type::MouseMove;
    if (change == Hover::Enter) {
        type = Event::Type::MouseEnter;
    } else if (change == Hover::Leave) {
        type = Event::Type::MouseLeave;
    }

    return {.type = type, .modifiers = platform::web::PageModifiers::read(modifiers), .fromPen = true, .pen = pen, .position = {position.x * density, position.y * density}};
}

// A turn past half a circle is a turn the other way.
Pen Events::readPen(float pressure, math::Vec2 tilt, float twist) noexcept {
    const float turn = twist > 180.0F ? twist - 360.0F : twist;
    return {.pressure = pressure, .tilt = {math::Math::radians(tilt.x), math::Math::radians(tilt.y)}, .rotation = math::Math::radians(turn)};
}

std::optional<input::MouseButton> Events::toMouseButton(int button) noexcept {
    switch (button) {
    case 0:
        return input::MouseButton::Left;
    case 1:
        return input::MouseButton::Middle;
    case 2:
        return input::MouseButton::Right;
    case 3:
        return input::MouseButton::Back;
    case 4:
        return input::MouseButton::Forward;
    default:
        return std::nullopt;
    }
}

} // namespace haylen::platform::worker
