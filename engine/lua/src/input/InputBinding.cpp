#include "input/InputBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/ScriptedScene.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/DeviceState.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/input/GamepadMappings.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/GamepadStick.hpp"
#include "haylen/input/Gamepads.hpp"
#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/GlyphSets.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/Recognizers.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/TextInput.hpp"
#include "input/ActionMapBinding.hpp"
#include "input/ActionSourceBinding.hpp"
#include "input/GamepadMotionBinding.hpp"
#include "input/InputEventsBinding.hpp"
#include "input/InputRecordingBinding.hpp"
#include "input/UserBinding.hpp"
#include "input/VirtualGamepadBinding.hpp"
#include "toolkit/WeakReference.hpp"

namespace haylen::lua::input {

haylen::input::Input& InputBinding::getInput(lua_State* L) {
    return lua::Runtime::getEngine(L).getService<haylen::input::Input>();
}

// Lua counts gamepads from one, like every other sequence in the language.
std::size_t InputBinding::readGamepadIndex(lua_State* L, int index) {
    const lua_Integer value = luaL_optinteger(L, index, 1);
    luaL_argcheck(L, value >= 1 && value <= static_cast<lua_Integer>(haylen::input::Input::kMaxGamepads), index, "gamepad index out of range");
    return static_cast<std::size_t>(value - 1);
}

haylen::input::MouseButton InputBinding::readMouseButton(lua_State* L, int index) {
    return lua_isnoneornil(L, index) ? haylen::input::MouseButton::Left : lua::Stack::read<haylen::input::MouseButton>(L, index);
}

int InputBinding::keyDown(lua_State* L) {
    lua::Stack::push(L, getInput(L).isKeyDown(lua::Stack::read<haylen::input::Key>(L, 1)));
    return 1;
}

int InputBinding::keyPressed(lua_State* L) {
    lua::Stack::push(L, getInput(L).isKeyPressed(lua::Stack::read<haylen::input::Key>(L, 1)));
    return 1;
}

int InputBinding::keyReleased(lua_State* L) {
    lua::Stack::push(L, getInput(L).isKeyReleased(lua::Stack::read<haylen::input::Key>(L, 1)));
    return 1;
}

int InputBinding::anyKeyPressed(lua_State* L) {
    lua::Stack::push(L, getInput(L).isAnyKeyPressed());
    return 1;
}

void InputBinding::pushModifiers(lua_State* L, haylen::input::KeyModifiers held) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, held.shift);
    lua_setfield(L, -2, "shift");
    lua::Stack::push(L, held.control);
    lua_setfield(L, -2, "control");
    lua::Stack::push(L, held.alt);
    lua_setfield(L, -2, "alt");
    lua::Stack::push(L, held.super);
    lua_setfield(L, -2, "super");
}

int InputBinding::modifiers(lua_State* L) {
    pushModifiers(L, getInput(L).getModifiers());
    return 1;
}

int InputBinding::text(lua_State* L) {
    std::string typed;
    for (const char32_t codePoint : getInput(L).getText()) {
        haylen::core::Utf8::append(typed, codePoint);
    }

    lua::Stack::push(L, typed);
    return 1;
}

int InputBinding::mouseDown(lua_State* L) {
    lua::Stack::push(L, getInput(L).isMouseDown(readMouseButton(L, 1)));
    return 1;
}

int InputBinding::mousePressed(lua_State* L) {
    lua::Stack::push(L, getInput(L).isMousePressed(readMouseButton(L, 1)));
    return 1;
}

int InputBinding::mouseReleased(lua_State* L) {
    lua::Stack::push(L, getInput(L).isMouseReleased(readMouseButton(L, 1)));
    return 1;
}

int InputBinding::pushPair(lua_State* L, haylen::math::Vec2 value) {
    lua::Stack::push(L, value.x);
    lua::Stack::push(L, value.y);
    return 2;
}

int InputBinding::mousePosition(lua_State* L) {
    return pushPair(L, getInput(L).getMousePosition());
}

int InputBinding::mouseFramebufferPosition(lua_State* L) {
    return pushPair(L, getInput(L).getMouseFramebufferPosition());
}

// Takes `mouseDelta({raw})`, where `raw` reads the raw movement of a locked mouse in the counts of the device instead of the movement in design units.
int InputBinding::mouseDelta(lua_State* L) {
    bool raw = false;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kMouseDeltaOptions})) {
        fields->read("raw", raw);
    }

    return pushPair(L, raw ? getInput(L).getMouseRawDelta() : getInput(L).getMouseDelta());
}

// A display names the scroll of that display, such as the car display of CarPlay, apart from the scroll of the window.
int InputBinding::mouseScroll(lua_State* L) {
    if (lua_isnoneornil(L, 1)) {
        return pushPair(L, getInput(L).getMouseScroll());
    }

    return pushPair(L, getInput(L).getMouseScroll(lua::Stack::read<std::string_view>(L, 1)));
}

int InputBinding::rotary(lua_State* L) {
    lua::Stack::push(L, getInput(L).getRotary());
    return 1;
}

// The positions of the window reach scripts in design units, and the positions of a display that a plugin provides in the points of that display.
haylen::math::Vec2 InputBinding::toEventPoint(lua_State* L, const haylen::platform::Event& event, haylen::math::Vec2 position) {
    if (!event.display.empty()) {
        return position;
    }

    return lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().toDesign(position);
}

haylen::math::Vec2 InputBinding::toEventDelta(lua_State* L, const haylen::platform::Event& event) {
    if (!event.display.empty()) {
        return event.delta;
    }

    return event.delta / lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>().getPixelsPerUnit();
}

int InputBinding::mouseInside(lua_State* L) {
    lua::Stack::push(L, getInput(L).isMouseInside());
    return 1;
}

int InputBinding::mouseReported(lua_State* L) {
    lua::Stack::push(L, getInput(L).isMouseReported());
    return 1;
}

int InputBinding::pointerCaptured(lua_State* L) {
    lua::Stack::push(L, getInput(L).isPointerCaptured());
    return 1;
}

int InputBinding::scrollCaptured(lua_State* L) {
    lua::Stack::push(L, getInput(L).isScrollCaptured());
    return 1;
}

int InputBinding::keyCaptured(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::input::ActionMaps>().getDefault()->isKeyCaptured(lua::Stack::read<haylen::input::Key>(L, 1)));
    return 1;
}

int InputBinding::gamepadButtonCaptured(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::input::ActionMaps>().getDefault()->isGamepadButtonCaptured(readGamepadIndex(L, 2), lua::Stack::read<haylen::input::GamepadButton>(L, 1)));
    return 1;
}

int InputBinding::gamepadAxisCaptured(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::input::ActionMaps>().getDefault()->isGamepadAxisCaptured(readGamepadIndex(L, 2), lua::Stack::read<haylen::input::GamepadAxis>(L, 1)));
    return 1;
}

void InputBinding::pushTouch(lua_State* L, const haylen::input::Touch& finger) {
    lua_createtable(L, 0, 10);
    lua::Stack::push(L, finger.id);
    lua_setfield(L, -2, "id");
    lua::Stack::push(L, finger.position.x);
    lua_setfield(L, -2, "x");
    lua::Stack::push(L, finger.position.y);
    lua_setfield(L, -2, "y");
    lua::Stack::push(L, finger.startPosition.x);
    lua_setfield(L, -2, "startX");
    lua::Stack::push(L, finger.startPosition.y);
    lua_setfield(L, -2, "startY");
    lua::Stack::push(L, finger.position.x - finger.previousPosition.x);
    lua_setfield(L, -2, "deltaX");
    lua::Stack::push(L, finger.position.y - finger.previousPosition.y);
    lua_setfield(L, -2, "deltaY");
    lua::Stack::push(L, finger.phase);
    lua_setfield(L, -2, "phase");
    lua::Stack::push(L, finger.duration);
    lua_setfield(L, -2, "duration");
    lua::Stack::push(L, finger.travel);
    lua_setfield(L, -2, "travel");
    lua::Stack::push(L, finger.reported);
    lua_setfield(L, -2, "reported");
    lua::Stack::push(L, finger.began);
    lua_setfield(L, -2, "began");
}

void InputBinding::pushTouches(lua_State* L, std::span<const haylen::input::Touch> fingers) {
    lua_createtable(L, static_cast<int>(fingers.size()), 0);
    for (std::size_t index = 0; index < fingers.size(); ++index) {
        pushTouch(L, fingers[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

int InputBinding::touches(lua_State* L) {
    pushTouches(L, getInput(L).getTouches());
    return 1;
}

int InputBinding::controlTouches(lua_State* L) {
    pushTouches(L, getInput(L).getControlTouches());
    return 1;
}

int InputBinding::findTouch(lua_State* L) {
    const haylen::input::Touch* found = getInput(L).findTouch(lua::Stack::read<std::uint64_t>(L, 1));
    if (found == nullptr) {
        lua_pushnil(L);
        return 1;
    }

    pushTouch(L, *found);
    return 1;
}

// Returns the gestures of this frame as `{type, x, y, deltaX, deltaY, scale, rotation}` tables, in design coordinates.
int InputBinding::gestures(lua_State* L) {
    const std::span<const haylen::input::Gesture> recognized = getInput(L).getRecognizers().getGestures();
    lua_createtable(L, static_cast<int>(recognized.size()), 0);
    for (std::size_t index = 0; index < recognized.size(); ++index) {
        const haylen::input::Gesture& gesture = recognized[index];
        lua_createtable(L, 0, 7);
        lua::Stack::push(L, gesture.type);
        lua_setfield(L, -2, "type");
        lua::Stack::push(L, gesture.position.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, gesture.position.y);
        lua_setfield(L, -2, "y");
        lua::Stack::push(L, gesture.delta.x);
        lua_setfield(L, -2, "deltaX");
        lua::Stack::push(L, gesture.delta.y);
        lua_setfield(L, -2, "deltaY");
        lua::Stack::push(L, gesture.scale);
        lua_setfield(L, -2, "scale");
        lua::Stack::push(L, gesture.rotation);
        lua_setfield(L, -2, "rotation");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Tunes recognition with `setGestureSettings({tapMaxDuration, tapMaxMovement, doubleTapInterval, doubleTapDistance, doubleClickInterval, doubleClickDistance, longPressDuration, swipeMinDistance, swipeMaxDuration, mouse})`.
int InputBinding::setGestureSettings(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kGestureFields});
    haylen::input::GestureRecognizer& recognizer = getGestures(L);
    recognizer.setSettings(recognizer.getAppSettings().with(readGestureSettings(fields)));
    return 0;
}

haylen::input::Settings::Gestures InputBinding::readGestureSettings(const lua::Options& fields) {
    haylen::input::Settings::Gestures settings;
    fields.read("tapMaxDuration", settings.tapMaxDuration);
    fields.read("tapMaxMovement", settings.tapMaxMovement);
    fields.read("doubleTapInterval", settings.doubleTapInterval);
    fields.read("doubleTapDistance", settings.doubleTapDistance);
    fields.read("doubleClickInterval", settings.doubleClickInterval);
    fields.read("doubleClickDistance", settings.doubleClickDistance);
    fields.read("longPressDuration", settings.longPressDuration);
    fields.read("swipeMinDistance", settings.swipeMinDistance);
    fields.read("swipeMaxDuration", settings.swipeMaxDuration);
    fields.read("mouse", settings.mouse);
    return settings;
}

// Changes settings for a while with `input.addSettings({gamepadDeadZone, scrollSpeed, mouseAsTouch, touchAsMouse, touchResampling, gestures}, {owner})` and returns the connection that ends the change. The settings of the gestures need the plugin that recognizes them.
int InputBinding::addSettings(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kSettingFields});
    haylen::input::Settings settings;
    fields.read("gamepadDeadZone", settings.gamepadDeadZone);
    fields.read("scrollSpeed", settings.scrollSpeed);
    fields.read("mouseAsTouch", settings.mouseAsTouch);
    fields.read("touchAsMouse", settings.touchAsMouse);
    fields.read("touchResampling", settings.touchResampling);
    if (fields.push("gestures")) {
        static_cast<void>(getGestures(L));
        lua::Table::requireType(L, "gestures", LUA_TTABLE);
        settings.gestures = readGestureSettings(lua::Options(L, -1, {kGestureFields}));
        lua_pop(L, 1);
    }

    const lua::Owners::Listener listener = lua::Owners::readOwner(L, 2);
    lua::Owners::pushConnection(L, listener, getInput(L).addSettings(settings, listener.lifetime));
    return 1;
}

// Returns the thresholds of gesture recognition that act now in the table format `setGestureSettings` accepts.
int InputBinding::gestureSettings(lua_State* L) {
    const haylen::input::GestureRecognizer::Settings settings = getGestures(L).getSettings();
    lua_createtable(L, 0, static_cast<int>(kGestureFields.size()));
    lua::Stack::push(L, settings.tapMaxDuration);
    lua_setfield(L, -2, "tapMaxDuration");
    lua::Stack::push(L, settings.tapMaxMovement);
    lua_setfield(L, -2, "tapMaxMovement");
    lua::Stack::push(L, settings.doubleTapInterval);
    lua_setfield(L, -2, "doubleTapInterval");
    lua::Stack::push(L, settings.doubleTapDistance);
    lua_setfield(L, -2, "doubleTapDistance");
    lua::Stack::push(L, settings.doubleClickInterval);
    lua_setfield(L, -2, "doubleClickInterval");
    lua::Stack::push(L, settings.doubleClickDistance);
    lua_setfield(L, -2, "doubleClickDistance");
    lua::Stack::push(L, settings.longPressDuration);
    lua_setfield(L, -2, "longPressDuration");
    lua::Stack::push(L, settings.swipeMinDistance);
    lua_setfield(L, -2, "swipeMinDistance");
    lua::Stack::push(L, settings.swipeMaxDuration);
    lua_setfield(L, -2, "swipeMaxDuration");
    lua::Stack::push(L, settings.mouse);
    lua_setfield(L, -2, "mouse");
    return 1;
}

// The recognizer of the gestures of the engine belongs to the plugin `haylen.input.gestures`, which an app may leave out.
haylen::input::GestureRecognizer& InputBinding::getGestures(lua_State* L) {
    haylen::input::GestureRecognizer* recognizer = lua::Runtime::getEngine(L).findService<haylen::input::GestureRecognizer>();
    if (recognizer == nullptr) {
        throw std::logic_error("The settings of the gestures belong to the plugin \"haylen.input.gestures\", which the app removes. Keep that plugin in the \"engine\" section of \"haylen.json\".");
    }

    return *recognizer;
}

int InputBinding::gamepadConnected(lua_State* L) {
    lua::Stack::push(L, getInput(L).getGamepad(readGamepadIndex(L, 1)).connected);
    return 1;
}

int InputBinding::gamepadName(lua_State* L) {
    lua::Stack::push(L, getInput(L).getGamepad(readGamepadIndex(L, 1)).name);
    return 1;
}

int InputBinding::gamepadLabels(lua_State* L) {
    lua::Stack::push(L, getInput(L).getGamepad(readGamepadIndex(L, 1)).labels);
    return 1;
}

// Returns the USB ids of a gamepad with `input.gamepadIds(index)` as `{vendor, product}`, in the keys that `input.addGamepadMapping` takes, or nil when its system reports none.
int InputBinding::gamepadIds(lua_State* L) {
    const haylen::input::GamepadState& state = getInput(L).getGamepad(readGamepadIndex(L, 1));
    if (state.vendor == 0) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    lua::Stack::push(L, state.vendor);
    lua_setfield(L, -2, "vendor");
    lua::Stack::push(L, state.product);
    lua_setfield(L, -2, "product");
    return 1;
}

haylen::platform::Rumble InputBinding::readRumble(lua_State* L, int index) {
    haylen::platform::Rumble rumble{.duration = kRumbleDuration};
    if (lua_isnoneornil(L, index)) {
        return rumble;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kRumbleOptions});
    fields.read("low", rumble.low);
    fields.read("high", rumble.high);
    fields.read("duration", rumble.duration);
    return rumble;
}

// Runs the motors of a gamepad with `rumble(index, {low, high, duration})`, where both motors at 0 stop it.
int InputBinding::rumble(lua_State* L) {
    const std::size_t index = readGamepadIndex(L, 1);
    const haylen::platform::Rumble rumble = readRumble(L, 2);
    lua::Runtime::getEngine(L).getService<haylen::input::Gamepads>().rumble(index, rumble);
    return 0;
}

// Returns the devices that plugins added, each as `{id, layout, name, controls}` with every control as `{name, kind}`.
int InputBinding::devices(lua_State* L) {
    const std::span<const haylen::input::DeviceState> added = getInput(L).getDevices();
    lua_createtable(L, static_cast<int>(added.size()), 0);
    for (std::size_t index = 0; index < added.size(); ++index) {
        const haylen::input::DeviceState& device = added[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, device.id);
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, device.layout);
        lua_setfield(L, -2, "layout");
        lua::Stack::push(L, device.name);
        lua_setfield(L, -2, "name");

        lua_createtable(L, static_cast<int>(device.controls.size()), 0);
        for (std::size_t slot = 0; slot < device.controls.size(); ++slot) {
            lua_createtable(L, 0, 2);
            lua::Stack::push(L, device.controls[slot].name);
            lua_setfield(L, -2, "name");
            lua::Stack::push(L, device.controls[slot].kind);
            lua_setfield(L, -2, "kind");
            lua_rawseti(L, -2, static_cast<lua_Integer>(slot + 1));
        }

        lua_setfield(L, -2, "controls");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns the numbers that the control of a path such as `<wheel>/steer` uses by its kind, one for a button or an axis, two for a `vector2` and three for a `vector3`, or nil while no device of the layout has the control.
int InputBinding::control(lua_State* L) {
    const std::optional<haylen::input::Input::ControlValue> found = getInput(L).findControl(lua::Stack::read<std::string_view>(L, 1));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    const haylen::math::Vec4 value = found->value;
    switch (found->kind) {
    case haylen::input::ControlKind::Button:
    case haylen::input::ControlKind::Axis:
        lua::Stack::push(L, value.x);
        return 1;
    case haylen::input::ControlKind::Vector2:
        return pushPair(L, {value.x, value.y});
    case haylen::input::ControlKind::Vector3:
        lua::Stack::push(L, value.x);
        lua::Stack::push(L, value.y);
        lua::Stack::push(L, value.z);
        return 3;
    }

    return 0;
}

int InputBinding::controlDown(lua_State* L) {
    lua::Stack::push(L, getInput(L).isControlDown(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int InputBinding::controlPressed(lua_State* L) {
    lua::Stack::push(L, getInput(L).isControlPressed(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int InputBinding::controlReleased(lua_State* L) {
    lua::Stack::push(L, getInput(L).isControlReleased(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// Runs the motors of a device that a plugin added with `rumbleDevice(id, {low, high, duration})`, through the plugin of the device.
int InputBinding::rumbleDevice(lua_State* L) {
    const auto id = lua::Stack::read<HaylenHandle>(L, 1);
    const haylen::platform::Rumble rumble = readRumble(L, 2);
    const haylen::input::DevicesClient registry(lua::Runtime::getEngine(L).findObject(haylen::core::Names::intern(haylen::input::DevicesClient::kName)));
    registry.rumble(id, rumble);
    return 0;
}

int InputBinding::gamepadDown(lua_State* L) {
    lua::Stack::push(L, getInput(L).isGamepadDown(readGamepadIndex(L, 2), lua::Stack::read<haylen::input::GamepadButton>(L, 1)));
    return 1;
}

int InputBinding::gamepadPressed(lua_State* L) {
    lua::Stack::push(L, getInput(L).isGamepadPressed(readGamepadIndex(L, 2), lua::Stack::read<haylen::input::GamepadButton>(L, 1)));
    return 1;
}

int InputBinding::gamepadReleased(lua_State* L) {
    lua::Stack::push(L, getInput(L).isGamepadReleased(readGamepadIndex(L, 2), lua::Stack::read<haylen::input::GamepadButton>(L, 1)));
    return 1;
}

int InputBinding::gamepadAxis(lua_State* L) {
    lua::Stack::push(L, getInput(L).getGamepadAxis(readGamepadIndex(L, 2), lua::Stack::read<haylen::input::GamepadAxis>(L, 1)));
    return 1;
}

int InputBinding::gamepadStick(lua_State* L) {
    const auto stick = lua::Stack::read<haylen::input::GamepadStick>(L, 1);
    return pushPair(L, getInput(L).getGamepadStick(readGamepadIndex(L, 2), stick));
}

// Returns the lowest index of a gamepad that pressed the button in this frame, or any button when none is named, or nil, which a screen where players join with their own gamepad reads.
int InputBinding::findGamepadPress(lua_State* L) {
    const haylen::input::Input& devices = getInput(L);
    const std::optional<haylen::input::GamepadButton> wanted = lua_isnoneornil(L, 1) ? std::nullopt : std::optional(lua::Stack::read<haylen::input::GamepadButton>(L, 1));
    for (std::size_t index = 0; index < haylen::input::Input::kMaxGamepads; ++index) {
        for (std::size_t code = 0; code < haylen::input::Controls::kGamepadButtonCount; ++code) {
            const auto button = static_cast<haylen::input::GamepadButton>(code);
            if ((!wanted || *wanted == button) && devices.isGamepadPressed(index, button)) {
                lua_pushinteger(L, static_cast<lua_Integer>(index + 1));
                return 1;
            }
        }
    }

    lua_pushnil(L);
    return 1;
}

int InputBinding::setGamepadDeadZone(lua_State* L) {
    getInput(L).setGamepadDeadZone(lua::Stack::read<float>(L, 1));
    return 0;
}

int InputBinding::gamepadDeadZone(lua_State* L) {
    lua::Stack::push(L, getInput(L).getGamepadDeadZone());
    return 1;
}

int InputBinding::setScrollSpeed(lua_State* L) {
    getInput(L).setScrollSpeed(lua::Stack::read<float>(L, 1));
    return 0;
}

int InputBinding::scrollSpeed(lua_State* L) {
    lua::Stack::push(L, getInput(L).getScrollSpeed());
    return 1;
}

int InputBinding::lastDevice(lua_State* L) {
    lua::Stack::push(L, getInput(L).getLastDevice());
    return 1;
}

template <typename Enum> void InputBinding::readChoice(lua_State* L, const char* field, Enum& target) {
    if (lua_getfield(L, 1, field) == LUA_TNIL) {
        lua_pop(L, 1);
        return;
    }

    const std::string_view name = lua::Stack::read<std::string_view>(L, -1);
    constexpr auto& kNames = haylen::core::EnumNames<Enum>::kNames;
    const std::optional<Enum> found = haylen::core::EnumNames<Enum>::fromName(name);
    if (!found) {
        std::string expected;
        for (std::size_t index = 0; index < kNames.size(); ++index) {
            expected += std::string(index == 0 ? "" : (index + 1 == kNames.size() ? " or " : ", ")) + "\"" + std::string(kNames[index].first) + "\"";
        }

        throw std::runtime_error(std::format("The option \"{}\" of a text field must be {}.", field, expected));
    }

    target = *found;
    lua_pop(L, 1);
}

// Starts editing the text field the app draws itself with `editText({text, selectionStart, selectionEnd, selectionBackward, x, y, width, height, keyboard, returnKey, autocapitalize, autocorrect, maxLength, contentType, choosing, rowMoves, canUndo, canRedo})`, where the place is in design coordinates, and follows it on every later call.
int InputBinding::editText(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kTextFieldOptions});
    haylen::input::AppTextField::State state;

    if (lua_getfield(L, 1, "text") != LUA_TSTRING) {
        throw std::runtime_error("A text field needs its \"text\" as a string.");
    }

    state.text = lua::Stack::read<std::string>(L, -1);
    lua_pop(L, 1);
    // A selection with one end given is a caret there, and one with no end given is a caret at the end of the text.
    const auto length = static_cast<int>(haylen::core::Utf8::countCodePoints(state.text));
    std::optional<int> start;
    std::optional<int> end;
    fields.read("selectionStart", start);
    fields.read("selectionEnd", end);
    state.selectionStart = start.value_or(end.value_or(length));
    state.selectionEnd = end.value_or(state.selectionStart);
    if (state.selectionStart < 0 || state.selectionEnd < state.selectionStart || state.selectionEnd > length) {
        throw std::runtime_error("The selection of a text field must run from 0 to the length of its text, with \"selectionStart\" not past \"selectionEnd\".");
    }

    fields.read("selectionBackward", state.selectionBackward);
    haylen::math::Rect2D place;
    fields.read("x", place.x);
    fields.read("y", place.y);
    fields.read("width", place.width);
    fields.read("height", place.height);
    const haylen::graphics::Viewport& viewport = lua::Runtime::getEngine(L).getService<haylen::graphics::Viewport>();
    state.bounds = haylen::math::Rect2D::fromMinMax(viewport.toFramebuffer(place.getMin()), viewport.toFramebuffer(place.getMax()));

    readChoice(L, "keyboard", state.options.keyboard);
    readChoice(L, "returnKey", state.options.returnKey);
    readChoice(L, "autocapitalize", state.options.capitalization);
    fields.read("autocorrect", state.options.autocorrect);
    fields.read("maxLength", state.options.maxLength);
    readChoice(L, "contentType", state.options.contentType);
    fields.read("choosing", state.options.choosing);
    fields.read("rowMoves", state.options.rowMoves);

    // An app that names either one keeps the history of its field.
    std::optional<bool> canUndo;
    std::optional<bool> canRedo;
    fields.read("canUndo", canUndo);
    fields.read("canRedo", canRedo);
    state.keepsHistory = canUndo || canRedo;
    state.options.canUndo = canUndo.value_or(false);
    state.options.canRedo = canRedo.value_or(false);
    lua::Runtime::getEngine(L).getService<haylen::input::AppTextField>().edit(std::move(state));
    return 0;
}

int InputBinding::finishText(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::input::AppTextField>().finish();
    return 0;
}

int InputBinding::editingText(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::input::AppTextField>().isEditing());
    return 1;
}

int InputBinding::setMouseAsTouch(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::input::PointerEmulation>().setMouseAsTouch(lua::Stack::read<bool>(L, 1));
    return 0;
}

int InputBinding::mouseAsTouch(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::input::PointerEmulation>().isMouseAsTouch());
    return 1;
}

int InputBinding::setTouchAsMouse(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::input::PointerEmulation>().setTouchAsMouse(lua::Stack::read<bool>(L, 1));
    return 0;
}

int InputBinding::setTouchResampling(lua_State* L) {
    getInput(L).setTouchResampling(lua::Stack::read<bool>(L, 1));
    return 0;
}

int InputBinding::touchResampling(lua_State* L) {
    lua::Stack::push(L, getInput(L).isTouchResampling());
    return 1;
}

int InputBinding::touchAsMouse(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::input::PointerEmulation>().isTouchAsMouse());
    return 1;
}

int InputBinding::setVirtualButton(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::input::VirtualInput>().setButton(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<bool>(L, 2));
    return 0;
}

int InputBinding::setVirtualStick(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::input::VirtualInput>().setStick(lua::Stack::read<std::string_view>(L, 1), {lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)});
    return 0;
}

int InputBinding::clearVirtual(lua_State* L) {
    lua::Runtime::getEngine(L).getService<haylen::input::VirtualInput>().clear();
    return 0;
}

// The kinds of input a listener names are the input types of the platform events, such as `keyDown`, `touchBegan` and `textEdited`.
haylen::platform::Event::Type InputBinding::readInputType(lua_State* L, int index) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, index);
    const std::optional<haylen::platform::Event::Type> type = haylen::core::EnumNames<haylen::platform::Event::Type>::fromName(name);
    if (type && haylen::platform::Event{.type = *type}.isInput()) {
        return *type;
    }

    std::string kinds;
    for (const auto& [kind, value] : haylen::core::EnumNames<haylen::platform::Event::Type>::kNames) {
        if (haylen::platform::Event{.type = value}.isInput()) {
            kinds += kinds.empty() ? "" : ", ";
            kinds += "\"" + std::string(kind) + "\"";
        }
    }

    throw std::runtime_error(std::format("The input \"{}\" is unknown. Listen to one of {}.", name, kinds));
}

// Hears one kind of input of the player with `input.on(type, fn, {owner})` in the input stage of the frame after it arrived. Whether the owner hears it is decided as each input arrives, so a scene hears it only while it takes input.
int InputBinding::on(lua_State* L) {
    const haylen::platform::Event::Type type = readInputType(L, 1);
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    std::shared_ptr<const lua::WeakReference> owner = listener.owner != 0 ? std::make_shared<const lua::WeakReference>(L, listener.owner) : nullptr;
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = getInput(L).on([function = listener.function, owner = std::move(owner), main, type](const haylen::platform::Event& event) {
        if (event.type == type) {
            deliver(*function, owner.get(), main, event);
        }
    }, listener.lifetime);
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Takes input of the player as it arrives with `input.addFilter(fn, {owner})`, before the state of the input, the UI and the app read it, and the function returns `true` to take an input. Whether the owner filters is decided as each input arrives, so a scene filters only while it takes input.
int InputBinding::addFilter(lua_State* L) {
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 1, 2);
    std::shared_ptr<const lua::WeakReference> owner = listener.owner != 0 ? std::make_shared<const lua::WeakReference>(L, listener.owner) : nullptr;
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = getInput(L).getFilters().add([function = listener.function, owner = std::move(owner), main](const haylen::platform::Event& event) {
        return filter(*function, owner.get(), main, event);
    }, listener.lifetime);
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Recognizes gestures with `input.addRecognizer(types, fn, {owner})`, where `fn(dt)` runs once in every frame that the owner takes input and emits the gestures of the types it names with `input.emitGesture`.
int InputBinding::addRecognizer(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    std::vector<std::string> types;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 1));
    for (lua_Integer index = 1; index <= count; ++index) {
        if (lua_rawgeti(L, 1, index) != LUA_TSTRING) {
            throw std::invalid_argument(std::format("The types of a recognizer are the names of its gestures, and entry {} is not one.", index));
        }

        types.emplace_back(lua::Stack::read<std::string_view>(L, -1));
        lua_pop(L, 1);
    }

    const lua::Owners::Listener listener = lua::Owners::readListener(L, 2, 3);
    std::shared_ptr<const lua::WeakReference> owner = listener.owner != 0 ? std::make_shared<const lua::WeakReference>(L, listener.owner) : nullptr;
    lua_State* main = lua::Runtime::getMainThread(L);
    const std::vector<std::string_view> names(types.begin(), types.end());

    // clang-format off
    haylen::input::Recognizers::Recognizer recognizer{
        .update = [function = listener.function, owner = std::move(owner), main](const haylen::input::Input& input) {
            recognize(*function, owner.get(), main, input.getFrameSeconds());
        },
        .cancel = {},
    };
    // clang-format on
    haylen::core::Connection connection = getInput(L).getRecognizers().add(std::move(recognizer), names, listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Emits a gesture with `input.emitGesture({type, x, y, deltaX, deltaY, scale, rotation})`, which the app reads in this frame while the recognizers run and in the next frame otherwise.
int InputBinding::emitGesture(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kGestureKeys});
    std::string type;
    haylen::input::Gesture gesture;
    fields.read("type", type);
    fields.read("x", gesture.position.x);
    fields.read("y", gesture.position.y);
    fields.read("deltaX", gesture.delta.x);
    fields.read("deltaY", gesture.delta.y);
    fields.read("scale", gesture.scale);
    fields.read("rotation", gesture.rotation);
    gesture.type = type;
    getInput(L).getRecognizers().emit(gesture);
    return 0;
}

// Adds a set of glyphs with `input.addGlyphSet(fn, {owner})`, where `fn(request)` returns the path of the image of the control of `{binding, gamepad, labels, gamepadName}`, or nil when the set has none.
int InputBinding::addGlyphSet(lua_State* L) {
    const lua::Owners::Listener listener = lua::Owners::readListener(L, 1, 2);
    lua_State* main = lua::Runtime::getMainThread(L);

    // clang-format off
    haylen::core::Connection connection = getInput(L).getGlyphSets().add([function = listener.function, main](const haylen::input::GlyphSets::Request& request) {
        return findGlyph(*function, main, request);
    }, listener.lifetime);
    // clang-format on
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Tells how gamepads label their face buttons with `input.addGamepadMapping({vendor, product, labels, owner})`, where `product` 0 or none names every gamepad of the maker, and returns the connection that removes the mapping.
int InputBinding::addGamepadMapping(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kGamepadMappingOptions});
    haylen::input::GamepadMappings::Mapping mapping;
    fields->read("vendor", mapping.vendor);
    fields->read("product", mapping.product);
    fields->read("labels", mapping.labels);

    const lua::Owners::Listener listener = lua::Owners::readOwner(L, fields);
    haylen::core::Connection connection = getInput(L).getGamepadMappings().add(mapping, listener.lifetime);
    lua::Owners::pushConnection(L, listener, std::move(connection));
    return 1;
}

// Returns the path of the image of a control with `input.glyph(binding, {gamepad})`, from the set of glyphs added last that has one, or nil when no set has one.
int InputBinding::glyph(lua_State* L) {
    const std::string_view binding = lua::Stack::read<std::string_view>(L, 1);
    lua_Integer gamepad = 1;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kGlyphOptions});
        fields.read("gamepad", gamepad);
    }

    luaL_argcheck(L, gamepad >= 1 && gamepad <= static_cast<lua_Integer>(haylen::input::Input::kMaxGamepads), 2, "gamepad index out of range");
    const std::string found = getInput(L).findGlyph(binding, static_cast<std::uint32_t>(gamepad));
    if (found.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, found);
    return 1;
}

// An owner that was collected hears nothing, and a listener without an owner hears what reaches the app while the game is not paused.
bool InputBinding::isHearing(const lua::WeakReference* owner, lua_State* L) {
    bool hearing = false;
    // clang-format off
    lua::Runtime::protectedRun(L, [owner, &hearing](lua_State* thread) {
        if (owner == nullptr) {
            hearing = lua::core::ScriptedScene::isHearingInput(thread, 0);
        } else if (owner->push(thread)) {
            hearing = lua::core::ScriptedScene::isHearingInput(thread, -1);
            lua_pop(thread, 1);
        }
    });
    // clang-format on

    return hearing;
}

void InputBinding::deliver(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, const haylen::platform::Event& event) {
    if (!isHearing(owner, L) || !function.push(L)) {
        return;
    }

    pushEvent(L, event);
    lua::Runtime::protectedCall(L, 1, 0);
}

bool InputBinding::filter(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, const haylen::platform::Event& event) {
    if (!isHearing(owner, L) || !function.push(L)) {
        return false;
    }

    pushEvent(L, event);
    lua::Runtime::protectedCall(L, 1, 1);
    const bool taken = lua_toboolean(L, -1) != 0;
    lua_pop(L, 1);
    return taken;
}

// A set whose owner was collected has no glyphs, and a set that returns nothing or no text has no glyph of the control.
std::string InputBinding::findGlyph(const lua::Owners::Function& function, lua_State* L, const haylen::input::GlyphSets::Request& request) {
    if (!function.push(L)) {
        return {};
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, request.binding);
    lua_setfield(L, -2, "binding");
    lua::Stack::push(L, static_cast<lua_Integer>(request.gamepad));
    lua_setfield(L, -2, "gamepad");
    lua::Stack::push(L, request.labels);
    lua_setfield(L, -2, "labels");
    lua::Stack::push(L, request.gamepadName);
    lua_setfield(L, -2, "gamepadName");
    lua::Runtime::protectedCall(L, 1, 1);
    std::string found = lua_type(L, -1) == LUA_TSTRING ? std::string(lua::Stack::read<std::string_view>(L, -1)) : std::string();
    lua_pop(L, 1);
    return found;
}

void InputBinding::recognize(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, float seconds) {
    if (!isHearing(owner, L) || !function.push(L)) {
        return;
    }

    lua::Stack::push(L, seconds);
    lua::Runtime::protectedCall(L, 1, 0);
}

int InputBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"keyDown", &lua::Binding::native<&keyDown>}, {"keyPressed", &lua::Binding::native<&keyPressed>}, {"keyReleased", &lua::Binding::native<&keyReleased>}, {"anyKeyPressed", &lua::Binding::native<&anyKeyPressed>}, {"modifiers", &lua::Binding::native<&modifiers>}, {"text", &lua::Binding::native<&text>}, {"mouseDown", &lua::Binding::native<&mouseDown>}, {"mousePressed", &lua::Binding::native<&mousePressed>}, {"mouseReleased", &lua::Binding::native<&mouseReleased>}, {"mousePosition", &lua::Binding::native<&mousePosition>}, {"mouseFramebufferPosition", &lua::Binding::native<&mouseFramebufferPosition>}, {"mouseDelta", &lua::Binding::native<&mouseDelta>}, {"mouseScroll", &lua::Binding::native<&mouseScroll>}, {"rotary", &lua::Binding::native<&rotary>}, {"mouseInside", &lua::Binding::native<&mouseInside>}, {"mouseReported", &lua::Binding::native<&mouseReported>}, {"pointerCaptured", &lua::Binding::native<&pointerCaptured>}, {"scrollCaptured", &lua::Binding::native<&scrollCaptured>}, {"keyCaptured", &lua::Binding::native<&keyCaptured>}, {"gamepadButtonCaptured", &lua::Binding::native<&gamepadButtonCaptured>}, {"gamepadAxisCaptured", &lua::Binding::native<&gamepadAxisCaptured>}, {"touches", &lua::Binding::native<&touches>}, {"controlTouches", &lua::Binding::native<&controlTouches>}, {"findTouch", &lua::Binding::native<&findTouch>}, {"gestures", &lua::Binding::native<&gestures>}, {"addSettings", &lua::Binding::native<&addSettings>}, {"setGestureSettings", &lua::Binding::native<&setGestureSettings>}, {"gestureSettings", &lua::Binding::native<&gestureSettings>}, {"gamepadConnected", &lua::Binding::native<&gamepadConnected>}, {"gamepadName", &lua::Binding::native<&gamepadName>}, {"gamepadLabels", &lua::Binding::native<&gamepadLabels>}, {"gamepadIds", &lua::Binding::native<&gamepadIds>}, {"rumble", &lua::Binding::native<&rumble>}, {"devices", &lua::Binding::native<&devices>}, {"control", &lua::Binding::native<&control>}, {"controlDown", &lua::Binding::native<&controlDown>}, {"controlPressed", &lua::Binding::native<&controlPressed>}, {"controlReleased", &lua::Binding::native<&controlReleased>}, {"rumbleDevice", &lua::Binding::native<&rumbleDevice>}, {"addActionSource", &lua::Binding::native<&ActionSourceBinding::add>}, {"gamepadDown", &lua::Binding::native<&gamepadDown>}, {"gamepadPressed", &lua::Binding::native<&gamepadPressed>}, {"gamepadReleased", &lua::Binding::native<&gamepadReleased>}, {"gamepadAxis", &lua::Binding::native<&gamepadAxis>}, {"gamepadStick", &lua::Binding::native<&gamepadStick>}, {"setGamepadDeadZone", &lua::Binding::native<&setGamepadDeadZone>}, {"gamepadDeadZone", &lua::Binding::native<&gamepadDeadZone>}, {"setScrollSpeed", &lua::Binding::native<&setScrollSpeed>}, {"scrollSpeed", &lua::Binding::native<&scrollSpeed>}, {"lastDevice", &lua::Binding::native<&lastDevice>}, {"editText", &lua::Binding::native<&editText>}, {"finishText", &lua::Binding::native<&finishText>}, {"editingText", &lua::Binding::native<&editingText>}, {"setMouseAsTouch", &lua::Binding::native<&setMouseAsTouch>}, {"mouseAsTouch", &lua::Binding::native<&mouseAsTouch>}, {"setTouchAsMouse", &lua::Binding::native<&setTouchAsMouse>}, {"touchAsMouse", &lua::Binding::native<&touchAsMouse>}, {"setTouchResampling", &lua::Binding::native<&setTouchResampling>}, {"touchResampling", &lua::Binding::native<&touchResampling>}, {"findGamepadPress", &lua::Binding::native<&findGamepadPress>}, {"setVirtualButton", &lua::Binding::native<&setVirtualButton>}, {"setVirtualStick", &lua::Binding::native<&setVirtualStick>}, {"clearVirtual", &lua::Binding::native<&clearVirtual>}, {"on", &lua::Binding::native<&on>}, {"addFilter", &lua::Binding::native<&addFilter>}, {"addRecognizer", &lua::Binding::native<&addRecognizer>}, {"emitGesture", &lua::Binding::native<&emitGesture>}, {"addGlyphSet", &lua::Binding::native<&addGlyphSet>}, {"addGamepadMapping", &lua::Binding::native<&addGamepadMapping>}, {"glyph", &lua::Binding::native<&glyph>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    ActionMapBinding::addFunctions(L);
    InputRecordingBinding::addFunctions(L);
    GamepadMotionBinding::addFunctions(L);
    UserBinding::addFunctions(L);
    InputEventsBinding::addFunctions(L);
    VirtualGamepadBinding::addFunctions(L);
    return 1;
}

void InputBinding::install(lua_State* L) {
    ActionMapBinding::install(L);
    InputRecordingBinding::install(L);
    ActionSourceBinding::install(L);
    GamepadMotionBinding::install(L);
    UserBinding::install(L);
    VirtualGamepadBinding::install(L);
    lua::Binding::preload(L, "haylen.input", &lua::Binding::native<&open>);
}

// A pen adds the field `pen` with what it reports to the table on the top of the stack, as `{pressure, tiltX, tiltY, rotation}`.
void InputBinding::pushPenField(lua_State* L, bool fromPen, const haylen::platform::Pen& pen) {
    if (!fromPen) {
        return;
    }

    lua_createtable(L, 0, 4);
    lua::Stack::push(L, pen.pressure);
    lua_setfield(L, -2, "pressure");
    lua::Stack::push(L, pen.tilt.x);
    lua_setfield(L, -2, "tiltX");
    lua::Stack::push(L, pen.tilt.y);
    lua_setfield(L, -2, "tiltY");
    lua::Stack::push(L, pen.rotation);
    lua_setfield(L, -2, "rotation");
    lua_setfield(L, -2, "pen");
}

void InputBinding::pushEvent(lua_State* L, const haylen::platform::Event& event) {
    lua_createtable(L, 0, 8);
    lua::Stack::push(L, event.type);
    lua_setfield(L, -2, "type");
    if (!event.display.empty()) {
        lua::Stack::push(L, event.display);
        lua_setfield(L, -2, "display");
    }

    switch (event.type) {
    case haylen::platform::Event::Type::KeyDown:
    case haylen::platform::Event::Type::KeyUp:
        lua::Stack::push(L, event.key);
        lua_setfield(L, -2, "key");
        lua::Stack::push(L, event.repeat);
        lua_setfield(L, -2, "repeat");
        break;
    case haylen::platform::Event::Type::Character: {
        std::string character;
        haylen::core::Utf8::append(character, event.character);
        lua::Stack::push(L, character);
        lua_setfield(L, -2, "character");
        break;
    }
    case haylen::platform::Event::Type::MouseDown:
    case haylen::platform::Event::Type::MouseUp: {
        const haylen::math::Vec2 position = toEventPoint(L, event, event.position);
        lua::Stack::push(L, event.mouseButton);
        lua_setfield(L, -2, "button");
        lua::Stack::push(L, position.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, position.y);
        lua_setfield(L, -2, "y");
        break;
    }
    case haylen::platform::Event::Type::MouseMove: {
        const haylen::math::Vec2 position = toEventPoint(L, event, event.position);
        const haylen::math::Vec2 delta = toEventDelta(L, event);
        lua::Stack::push(L, position.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, position.y);
        lua_setfield(L, -2, "y");
        lua::Stack::push(L, delta.x);
        lua_setfield(L, -2, "deltaX");
        lua::Stack::push(L, delta.y);
        lua_setfield(L, -2, "deltaY");
        pushPenField(L, event.fromPen, event.pen);
        break;
    }
    case haylen::platform::Event::Type::MouseEnter:
    case haylen::platform::Event::Type::MouseLeave:
        pushPenField(L, event.fromPen, event.pen);
        return;
    case haylen::platform::Event::Type::MouseScroll:
        lua::Stack::push(L, event.scroll.x);
        lua_setfield(L, -2, "scrollX");
        lua::Stack::push(L, event.scroll.y);
        lua_setfield(L, -2, "scrollY");
        lua::Stack::push(L, event.preciseScroll);
        lua_setfield(L, -2, "precise");
        break;
    case haylen::platform::Event::Type::Rotary:
        lua::Stack::push(L, event.rotation);
        lua_setfield(L, -2, "rotation");
        break;
    case haylen::platform::Event::Type::TouchBegan:
    case haylen::platform::Event::Type::TouchMoved:
    case haylen::platform::Event::Type::TouchEnded:
    case haylen::platform::Event::Type::TouchCancelled:
        lua_createtable(L, static_cast<int>(event.touchCount), 0);
        for (std::size_t index = 0; index < event.touchCount; ++index) {
            const haylen::platform::TouchPoint& point = event.touches[index];
            const haylen::math::Vec2 position = toEventPoint(L, event, point.position);
            lua_createtable(L, 0, 4);
            lua::Stack::push(L, point.id);
            lua_setfield(L, -2, "id");
            lua::Stack::push(L, position.x);
            lua_setfield(L, -2, "x");
            lua::Stack::push(L, position.y);
            lua_setfield(L, -2, "y");
            lua::Stack::push(L, point.changed);
            lua_setfield(L, -2, "changed");
            pushPenField(L, point.fromPen, point.pen);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "touches");
        lua::Stack::push(L, event.resampled);
        lua_setfield(L, -2, "resampled");
        break;
    case haylen::platform::Event::Type::TextEdited:
        lua::Stack::push(L, event.textEdit.field);
        lua_setfield(L, -2, "field");
        lua::Stack::push(L, event.textEdit.text);
        lua_setfield(L, -2, "text");
        lua::Stack::push(L, event.textEdit.selectionStart);
        lua_setfield(L, -2, "selectionStart");
        lua::Stack::push(L, event.textEdit.selectionEnd);
        lua_setfield(L, -2, "selectionEnd");
        if (event.textEdit.isComposing()) {
            lua::Stack::push(L, event.textEdit.compositionStart);
            lua_setfield(L, -2, "compositionStart");
            lua::Stack::push(L, event.textEdit.compositionEnd);
            lua_setfield(L, -2, "compositionEnd");
        }

        return;
    case haylen::platform::Event::Type::TextAction:
        lua::Stack::push(L, event.textEdit.field);
        lua_setfield(L, -2, "field");
        lua::Stack::push(L, event.textAction);
        lua_setfield(L, -2, "action");
        return;
    case haylen::platform::Event::Type::TextCommand:
        lua::Stack::push(L, event.textEdit.field);
        lua_setfield(L, -2, "field");
        lua::Stack::push(L, event.textCommand);
        lua_setfield(L, -2, "command");
        return;
    case haylen::platform::Event::Type::TextAutofilled:
        lua::Stack::push(L, event.textEdit.field);
        lua_setfield(L, -2, "field");
        lua::Stack::push(L, event.textEdit.text);
        lua_setfield(L, -2, "text");
        return;
    default:
        return;
    }

    // Every input event carries the modifier keys held when it happened.
    pushModifiers(L, event.modifiers);
    lua_setfield(L, -2, "modifiers");
}

} // namespace haylen::lua::input
