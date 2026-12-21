#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/input/GlyphSets.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/input/Touch.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/Pen.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::input {
class Input;
}

namespace haylen::lua {
class WeakReference;
}

namespace haylen::lua::input {
// Installs `haylen.input`, which reads the keyboard, the mouse, touches, gamepads, gestures, virtual controls and the action map.
class InputBinding final {
  public:
    // The stick of a gamepad that `input.gamepadStick` reads.
    enum class Stick { Left, Right };

    static void install(lua_State* L);

    // Pushes an event as a table with positions converted to design coordinates, or in the points of the display that a plugin provides for an event of that display, whose id the field `display` names.
    static void pushEvent(lua_State* L, const haylen::platform::Event& event);

  private:
    static constexpr std::array<std::string_view, 14> kTextFieldOptions{"text", "selectionStart", "selectionEnd", "x", "y", "width", "height", "keyboard", "returnKey", "autocapitalize", "autocorrect", "maxLength", "contentType", "choosing"};
    static constexpr std::array<std::string_view, 3> kRumbleOptions{"low", "high", "seconds"};
    static constexpr float kRumbleSeconds = 0.2F;
    static constexpr std::array<std::string_view, 1> kGlyphOptions{"gamepad"};
    static constexpr std::array<std::string_view, 1> kMouseDeltaOptions{"raw"};
    static constexpr std::array<std::string_view, 7> kGestureKeys{"type", "x", "y", "dx", "dy", "scale", "rotation"};
    static constexpr std::array<std::string_view, 8> kGestureFields{"tapMaxDuration", "tapMaxMovement", "doubleTapInterval", "doubleTapDistance", "longPressDuration", "swipeMinDistance", "swipeMaxDuration", "mouse"};

    // The motors of a rumble that a table of the options of a rumble names.
    struct Rumble {
        float low = 0.0F;
        float high = 0.0F;
        float seconds = kRumbleSeconds;
    };

    [[nodiscard]] static haylen::input::Input& getInput(lua_State* L);
    [[nodiscard]] static Rumble readRumble(lua_State* L, int index);
    [[nodiscard]] static std::size_t readGamepadIndex(lua_State* L, int index);
    [[nodiscard]] static haylen::input::MouseButton readMouseButton(lua_State* L, int index);
    static void pushModifiers(lua_State* L, haylen::input::KeyModifiers held);
    static int pushPair(lua_State* L, haylen::math::Vec2 value);
    static void pushTouch(lua_State* L, const haylen::input::Touch& finger);
    static void pushPenField(lua_State* L, bool fromPen, const haylen::platform::Pen& pen);
    static void pushTouches(lua_State* L, std::span<const haylen::input::Touch> fingers);
    [[nodiscard]] static haylen::math::Vec2 toEventPoint(lua_State* L, const haylen::platform::Event& event, haylen::math::Vec2 position);
    [[nodiscard]] static haylen::math::Vec2 toEventDelta(lua_State* L, const haylen::platform::Event& event);
    [[nodiscard]] static haylen::platform::Event::Type readInputType(lua_State* L, int index);
    [[nodiscard]] static bool isHearing(const lua::WeakReference* owner, lua_State* L);
    static void deliver(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, const haylen::platform::Event& event);
    [[nodiscard]] static bool filter(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, const haylen::platform::Event& event);
    [[nodiscard]] static std::string findGlyph(const lua::Owners::Function& function, lua_State* L, const haylen::input::GlyphSets::Request& request);
    static void recognize(const lua::Owners::Function& function, const lua::WeakReference* owner, lua_State* L, float seconds);

    static int keyDown(lua_State* L);
    static int keyPressed(lua_State* L);
    static int keyReleased(lua_State* L);
    static int anyKeyPressed(lua_State* L);
    static int modifiers(lua_State* L);
    static int text(lua_State* L);
    static int mouseDown(lua_State* L);
    static int mousePressed(lua_State* L);
    static int mouseReleased(lua_State* L);
    static int mousePosition(lua_State* L);
    static int mouseFramebufferPosition(lua_State* L);
    static int mouseDelta(lua_State* L);
    static int mouseScroll(lua_State* L);
    static int mouseInside(lua_State* L);
    static int pointerCaptured(lua_State* L);
    static int keyCaptured(lua_State* L);
    static int gamepadButtonCaptured(lua_State* L);
    static int gamepadAxisCaptured(lua_State* L);
    static int touches(lua_State* L);
    static int controlTouches(lua_State* L);
    static int findTouch(lua_State* L);
    static int gestures(lua_State* L);
    static int setGestureSettings(lua_State* L);
    static int gestureSettings(lua_State* L);
    static int gamepadConnected(lua_State* L);
    static int gamepadName(lua_State* L);
    static int gamepadLabels(lua_State* L);
    static int rumble(lua_State* L);
    static int devices(lua_State* L);
    static int control(lua_State* L);
    static int controlDown(lua_State* L);
    static int controlPressed(lua_State* L);
    static int controlReleased(lua_State* L);
    static int rumbleDevice(lua_State* L);
    static int gamepadDown(lua_State* L);
    static int gamepadPressed(lua_State* L);
    static int gamepadReleased(lua_State* L);
    static int gamepadAxis(lua_State* L);
    static int gamepadStick(lua_State* L);
    static int findGamepadPress(lua_State* L);
    static int setGamepadDeadzone(lua_State* L);
    static int gamepadDeadzone(lua_State* L);
    static int setScrollSpeed(lua_State* L);
    static int scrollSpeed(lua_State* L);
    static int lastDevice(lua_State* L);
    static int editText(lua_State* L);
    static int finishText(lua_State* L);
    static int editingText(lua_State* L);
    template <typename Enum> static void readChoice(lua_State* L, const char* field, Enum& target);
    static int setMouseAsTouch(lua_State* L);
    static int mouseAsTouch(lua_State* L);
    static int setTouchAsMouse(lua_State* L);
    static int touchAsMouse(lua_State* L);
    static int setVirtualButton(lua_State* L);
    static int setVirtualStick(lua_State* L);
    static int clearVirtual(lua_State* L);
    static int on(lua_State* L);
    static int addFilter(lua_State* L);
    static int addRecognizer(lua_State* L);
    static int emitGesture(lua_State* L);
    static int addGlyphSet(lua_State* L);
    static int glyph(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::input

namespace haylen::core {

template <> struct EnumNames<haylen::lua::input::InputBinding::Stick> : EnumTable<haylen::lua::input::InputBinding::Stick> {
    static constexpr std::array<Entry, 2> kNames{{{"left", Value::Left}, {"right", Value::Right}}};
};

} // namespace haylen::core
