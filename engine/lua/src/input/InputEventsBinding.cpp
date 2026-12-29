#include "input/InputEventsBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cmath>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/TouchPoint.hpp"

namespace haylen::lua::input {

void InputEventsBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"emit", &lua::Binding::native<&emit>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

// Posts the input of a list with `emit(inputs)`, each input a table as `input.on` hears it, with positions in design units, which the engine handles in order at the start of the next frame. A mouse input without a place happens where the mouse is, a move without `deltaX` and `deltaY` moves from there, and the modifiers of an input are those held, as the keys before it in the list leave them, unless it names its own.
int InputEventsBinding::emit(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::input::Input& state = engine.getService<haylen::input::Input>();
    Reading reading{.viewport = engine.getService<haylen::graphics::Viewport>(), .modifiers = state.getModifiers(), .mouse = state.getMouseFramebufferPosition()};
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 1));

    // Every input is read before any is posted, so a list with a mistake posts nothing.
    Reading checking = reading;
    for (lua_Integer entry = 1; entry <= count; ++entry) {
        static_cast<void>(readEntry(L, entry, checking));
    }

    for (lua_Integer entry = 1; entry <= count; ++entry) {
        engine.postInput(readEntry(L, entry, reading));
    }

    return 0;
}

haylen::platform::Event InputEventsBinding::readEntry(lua_State* L, lua_Integer entry, Reading& reading) {
    lua_rawgeti(L, 1, entry);
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument(std::format("The input {} of \"input.emit\" is no table. Post each input as a table, such as {{type = 'keyDown', key = 'space'}}.", entry));
    }

    const haylen::platform::Event event = readEvent(L, lua_gettop(L), reading);
    lua_pop(L, 1);
    return event;
}

bool InputEventsBinding::isPosted(haylen::platform::Event::Type type) noexcept {
    using Type = haylen::platform::Event::Type;
    switch (type) {
    case Type::KeyDown:
    case Type::KeyUp:
    case Type::Character:
    case Type::MouseDown:
    case Type::MouseUp:
    case Type::MouseMove:
    case Type::MouseScroll:
    case Type::MouseEnter:
    case Type::MouseLeave:
    case Type::TouchBegan:
    case Type::TouchMoved:
    case Type::TouchEnded:
    case Type::TouchCancelled:
    case Type::Rotary:
        return true;
    default:
        return false;
    }
}

// The fields of a table follow the input that `input.on` hears, and a field that the type of the input does not take is a mistake of the app.
haylen::platform::Event InputEventsBinding::readEvent(lua_State* L, int index, Reading& reading) {
    if (lua_getfield(L, index, "type") != LUA_TSTRING) {
        throw std::invalid_argument("Every input of \"input.emit\" names its \"type\", such as \"keyDown\", \"mouseMove\" or \"touchBegan\".");
    }

    const std::optional<haylen::platform::Event::Type> type = haylen::core::EnumNames<haylen::platform::Event::Type>::fromName(lua::Stack::read<std::string_view>(L, -1));
    lua_pop(L, 1);
    if (!type || !isPosted(*type)) {
        throw std::invalid_argument("An app posts the inputs \"keyDown\", \"keyUp\", \"character\", \"mouseDown\", \"mouseUp\", \"mouseMove\", \"mouseScroll\", \"mouseEnter\", \"mouseLeave\", \"touchBegan\", \"touchMoved\", \"touchEnded\", \"touchCancelled\" and \"rotary\", and the type of an input names none of them.");
    }

    haylen::platform::Event event{};
    event.type = *type;
    event.modifiers = reading.modifiers;
    std::optional<float> x;
    std::optional<float> y;
    std::optional<float> deltaX;
    std::optional<float> deltaY;
    bool hasKey = false;
    bool hasCharacter = false;
    bool hasTouches = false;

    // clang-format off
    lua::Table::readFields(L, index, kEventFields, {}, [&](std::string_view key) {
        if (key == "type") {
            return;
        }

        if (!takes(event.type, key)) {
            throw std::invalid_argument(std::format("The input \"{}\" takes no field \"{}\".", haylen::core::EnumNames<haylen::platform::Event::Type>::name(event.type), key));
        }

        if (key == "key") {
            lua::Table::readValue(L, key, event.key);
            hasKey = true;
        } else if (key == "repeat") {
            lua::Table::readValue(L, key, event.repeat);
        } else if (key == "modifiers") {
            event.modifiers = readModifiers(L);
        } else if (key == "character") {
            event.character = readCharacter(L);
            hasCharacter = true;
        } else if (key == "button") {
            lua::Table::readValue(L, key, event.mouseButton);
        } else if (key == "x") {
            lua::Table::readValue(L, key, x.emplace());
        } else if (key == "y") {
            lua::Table::readValue(L, key, y.emplace());
        } else if (key == "deltaX") {
            lua::Table::readValue(L, key, deltaX.emplace());
        } else if (key == "deltaY") {
            lua::Table::readValue(L, key, deltaY.emplace());
        } else if (key == "scrollX") {
            lua::Table::readValue(L, key, event.scroll.x);
        } else if (key == "scrollY") {
            lua::Table::readValue(L, key, event.scroll.y);
        } else if (key == "precise") {
            lua::Table::readValue(L, key, event.preciseScroll);
        } else if (key == "rotation") {
            lua::Table::readValue(L, key, event.rotation);
        } else {
            readTouches(L, reading, event);
            hasTouches = true;
        }
    });
    // clang-format on

    requireFields(event, hasKey, hasCharacter, hasTouches);
    if (x.has_value() != y.has_value() || deltaX.has_value() != deltaY.has_value()) {
        throw std::invalid_argument(std::format("The input \"{}\" names \"x\" and \"y\" together, and \"deltaX\" and \"deltaY\" together.", haylen::core::EnumNames<haylen::platform::Event::Type>::name(event.type)));
    }

    using Type = haylen::platform::Event::Type;
    const bool pointer = event.type == Type::MouseDown || event.type == Type::MouseUp || event.type == Type::MouseMove;
    if (pointer) {
        event.position = x ? reading.viewport.toFramebuffer({*x, *y}) : reading.mouse;
        event.delta = deltaX ? haylen::math::Vec2(*deltaX, *deltaY) * reading.viewport.getPixelsPerUnit() : event.position - reading.mouse;
        reading.mouse = event.position;
    }

    if (!event.position.isFinite() || !event.delta.isFinite() || !event.scroll.isFinite() || !std::isfinite(event.rotation)) {
        throw std::invalid_argument(std::format("The places, moves, scrolls and turns of the input \"{}\" are finite numbers.", haylen::core::EnumNames<haylen::platform::Event::Type>::name(event.type)));
    }

    if (event.type == Type::KeyDown || event.type == Type::KeyUp) {
        followModifier(event.key, event.type == Type::KeyDown, reading.modifiers);
    }

    return event;
}

// The fingers are a list of `{id, x, y, changed}` tables, where a finger that the input does not move or lift leaves `changed` false.
void InputEventsBinding::readTouches(lua_State* L, const Reading& reading, haylen::platform::Event& event) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The field \"touches\" of an input is a list of fingers, such as {{id = 1, x = 100, y = 200}}.");
    }

    const int list = lua_gettop(L);
    const auto count = static_cast<std::size_t>(lua_rawlen(L, list));
    if (count == 0 || count > haylen::platform::Event::kMaxTouchPoints) {
        throw std::invalid_argument(std::format("An input of fingers holds from 1 to {} fingers.", haylen::platform::Event::kMaxTouchPoints));
    }

    for (std::size_t index = 0; index < count; ++index) {
        lua_rawgeti(L, list, static_cast<lua_Integer>(index + 1));
        if (!lua_istable(L, -1)) {
            throw std::invalid_argument(std::format("The finger {} of an input is no table. Name each finger as {{id = 1, x = 100, y = 200}}.", index + 1));
        }

        haylen::platform::TouchPoint& point = event.touches[index];
        haylen::math::Vec2 place{};
        point.changed = true;
        // clang-format off
        lua::Table::readFields(L, lua_gettop(L), kTouchFields, {}, [L, &point, &place](std::string_view key) {
            if (key == "id") {
                lua::Table::readValue(L, key, point.id);
            } else if (key == "x") {
                lua::Table::readValue(L, key, place.x);
            } else if (key == "y") {
                lua::Table::readValue(L, key, place.y);
            } else {
                lua::Table::readValue(L, key, point.changed);
            }
        });
        // clang-format on

        point.position = reading.viewport.toFramebuffer(place);
        if (!point.position.isFinite()) {
            throw std::invalid_argument(std::format("The place of the finger {} of an input is a pair of finite numbers.", index + 1));
        }

        lua_pop(L, 1);
    }

    event.touchCount = count;
}

haylen::input::KeyModifiers InputEventsBinding::readModifiers(lua_State* L) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The field \"modifiers\" of an input is a table of the modifier keys it holds, such as {shift = true}.");
    }

    haylen::input::KeyModifiers held;
    // clang-format off
    lua::Table::readFields(L, lua_gettop(L), kModifierFields, {}, [L, &held](std::string_view key) {
        if (key == "shift") {
            lua::Table::readValue(L, key, held.shift);
        } else if (key == "control") {
            lua::Table::readValue(L, key, held.control);
        } else if (key == "alt") {
            lua::Table::readValue(L, key, held.alt);
        } else {
            lua::Table::readValue(L, key, held.super);
        }
    });
    // clang-format on
    return held;
}

char32_t InputEventsBinding::readCharacter(lua_State* L) {
    const std::string_view text = lua_type(L, -1) == LUA_TSTRING ? lua::Stack::read<std::string_view>(L, -1) : std::string_view();
    if (!haylen::core::Utf8::isValid(text) || haylen::core::Utf8::countCodePoints(text) != 1) {
        throw std::invalid_argument("The field \"character\" of an input is a text of one character, such as \"a\" or \"é\".");
    }

    std::size_t offset = 0;
    return haylen::core::Utf8::decode(text, offset);
}

// Every input takes its modifiers, and each type the fields that `input.on` hears for it.
bool InputEventsBinding::takes(haylen::platform::Event::Type type, std::string_view field) noexcept {
    using Type = haylen::platform::Event::Type;
    if (field == "modifiers") {
        return true;
    }

    switch (type) {
    case Type::KeyDown:
    case Type::KeyUp:
        return field == "key" || field == "repeat";
    case Type::Character:
        return field == "character";
    case Type::MouseDown:
    case Type::MouseUp:
        return field == "button" || field == "x" || field == "y";
    case Type::MouseMove:
        return field == "x" || field == "y" || field == "deltaX" || field == "deltaY";
    case Type::MouseScroll:
        return field == "scrollX" || field == "scrollY" || field == "precise";
    case Type::Rotary:
        return field == "rotation";
    case Type::TouchBegan:
    case Type::TouchMoved:
    case Type::TouchEnded:
    case Type::TouchCancelled:
        return field == "touches";
    default:
        return false;
    }
}

void InputEventsBinding::requireFields(const haylen::platform::Event& event, bool hasKey, bool hasCharacter, bool hasTouches) {
    using Type = haylen::platform::Event::Type;
    const std::string_view name = haylen::core::EnumNames<Type>::name(event.type);
    const bool key = event.type == Type::KeyDown || event.type == Type::KeyUp;
    const bool touch = event.type == Type::TouchBegan || event.type == Type::TouchMoved || event.type == Type::TouchEnded || event.type == Type::TouchCancelled;
    if (key && (!hasKey || event.key == haylen::input::Key::Unknown)) {
        throw std::invalid_argument(std::format("The input \"{}\" names its \"key\", such as \"space\".", name));
    }

    if (event.type == Type::Character && !hasCharacter) {
        throw std::invalid_argument("The input \"character\" names its \"character\", such as \"a\".");
    }

    if (touch && !hasTouches) {
        throw std::invalid_argument(std::format("The input \"{}\" names its \"touches\", a list of fingers such as {{{{id = 1, x = 100, y = 200}}}}.", name));
    }
}

// A modifier key that goes down or up changes the modifiers of the inputs after it in the list, as a keyboard does.
void InputEventsBinding::followModifier(haylen::input::Key key, bool down, haylen::input::KeyModifiers& modifiers) noexcept {
    using Key = haylen::input::Key;
    switch (key) {
    case Key::LeftShift:
    case Key::RightShift:
        modifiers.shift = down;
        return;
    case Key::LeftControl:
    case Key::RightControl:
        modifiers.control = down;
        return;
    case Key::LeftAlt:
    case Key::RightAlt:
        modifiers.alt = down;
        return;
    case Key::LeftSuper:
    case Key::RightSuper:
        modifiers.super = down;
        return;
    default:
        return;
    }
}

} // namespace haylen::lua::input
