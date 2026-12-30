#pragma once

#include <array>
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/OwnedList.hpp"
#include "haylen/core/Signal.hpp"
#include "haylen/input/ActionSources.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/DeviceState.hpp"
#include "haylen/input/Filters.hpp"
#include "haylen/input/GamepadMappings.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/GamepadStick.hpp"
#include "haylen/input/GlyphSets.hpp"
#include "haylen/input/InputDevice.hpp"
#include "haylen/input/KeyModifiers.hpp"
#include "haylen/input/Recognizers.hpp"
#include "haylen/input/Settings.hpp"
#include "haylen/input/Touch.hpp"
#include "haylen/input/Triggers.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/InputClock.hpp"

namespace haylen::graphics {
class Viewport;
}

namespace haylen::input {

// Raw device state for the current frame. Positions are in design coordinates.
class Input final {
  public:
    static constexpr std::string_view kService = "haylen.input.Input";

    static constexpr std::size_t kMaxGamepads = 8;
    // A precise scroll counts as one step of a wheel for every this many points of the screen it moves.
    static constexpr float kPointsPerLine = 40.0F;

    // A control of a device is down while its value lies at least this far from 0.
    static constexpr float kControlDownPoint = 0.5F;

    using Listener = std::function<void(const platform::Event& event)>;

    // The value that a control of a device holds, with the kind that says how many of its numbers it uses.
    struct ControlValue {
        ControlKind kind = ControlKind::Button;
        math::Vec4 value{};
    };

    void handleEvent(const platform::Event& event, const graphics::Viewport& viewport);

    // Hears the input of the player, keys, text, the mouse and touches, in the order it arrived, in the stage `haylen.stage.input` of the next frame, until the owner ends, after the listeners that began to listen before it, such as a plugin from its start. Every other fact of the platform reaches plugins as an event of the event bus.
    core::Connection on(Listener listener, core::Lifetime owner);

    // Hands one input of the player to every listener, which the engine does in the stage `haylen.stage.input`. Every listener hears it even when one of them fails, and the first failure is thrown again once the last listener heard it.
    void dispatch(const platform::Event& event);

    // Drops every listener, filter, recognizer and set of glyphs, which the engine does before its plugins go, so nothing that the scripts of the app added outlives their runtime.
    void removeAll() noexcept;
    void updateGamepads(std::span<const GamepadState> states);

    // Hides the buttons of the gamepads that are down until they are let go or pressed again, which the engine does in its first frame, so a press that began before the app, such as the buttons of the hold that left an app that another app launched, never reaches it.
    void hideHeldButtons() noexcept;
    // Moves the time of the input on by the seconds of a frame, which ages the touches and which the triggers of the action maps measure their holds and taps by, so the engine does it before the action maps update. The moment of the frame, in nanoseconds of `platform::InputClock`, tells how long ago a finger landed since the frame before.
    void advance(float seconds, std::uint64_t now = platform::InputClock::now()) noexcept;
    [[nodiscard]] float getFrameSeconds() const noexcept {
        return frameSeconds;
    }
    void endFrame();

    // Releases every held key, modifier and mouse button and cancels every touch, which the engine does when the app loses focus or leaves the foreground.
    void releaseAll() noexcept;

    // Keeps the pointer and the fingers on the same screen points when the app changes how design space maps onto the screen.
    void followViewport(const graphics::Viewport& previous, const graphics::Viewport& viewport) noexcept;

    [[nodiscard]] bool isKeyDown(Key key) const noexcept;
    [[nodiscard]] bool isKeyPressed(Key key) const noexcept;
    [[nodiscard]] bool isKeyReleased(Key key) const noexcept;
    [[nodiscard]] bool isAnyKeyPressed() const noexcept {
        return keysPressed.any();
    }
    [[nodiscard]] KeyModifiers getModifiers() const noexcept {
        return modifiers;
    }
    [[nodiscard]] std::span<const char32_t> getText() const noexcept {
        return text;
    }

    [[nodiscard]] bool isMouseDown(MouseButton button) const noexcept;
    [[nodiscard]] bool isMousePressed(MouseButton button) const noexcept;
    [[nodiscard]] bool isMouseReleased(MouseButton button) const noexcept;
    [[nodiscard]] math::Vec2 getMousePosition() const noexcept {
        return mousePosition;
    }
    [[nodiscard]] math::Vec2 getMouseFramebufferPosition() const noexcept {
        return mouseFramebufferPosition;
    }
    [[nodiscard]] math::Vec2 getMouseDelta() const noexcept {
        return mouseDelta;
    }
    // How far the locked mouse moved in the frame in the counts of the device, without the acceleration of the system, while the window holds it with the option `raw` of `Window::setMouseMode`, and zero otherwise.
    [[nodiscard]] math::Vec2 getMouseRawDelta() const noexcept {
        return mouseRawDelta;
    }
    // The scroll of the frame in steps of a wheel, where precise scrolls count `kPointsPerLine` points as a step.
    [[nodiscard]] math::Vec2 getMouseScroll() const noexcept {
        return mouseScroll;
    }
    // The scroll of the frame on a display that a plugin provides, such as a pan on the car display of CarPlay, in the same steps, which never adds to the scroll of the window.
    [[nodiscard]] math::Vec2 getMouseScroll(std::string_view display) const noexcept;
    // How far the rotary input of the device turned in the frame, such as the crown or the bezel of a watch, in steps of the device, with positive values clockwise.
    [[nodiscard]] float getRotary() const noexcept {
        return rotary;
    }
    [[nodiscard]] bool isMouseInside() const noexcept {
        return mouseInside;
    }

    // Whether the mouse reported its place since the window last changed, as `Touch::reported` tells of a finger. Until then its position is where it would be if it had kept its place in the window, which a window that goes to full screen moves too.
    [[nodiscard]] bool isMouseReported() const noexcept {
        return mouseReported;
    }

    // The UI captures the pointer while it is over something the interface owns, and the action map ignores mouse buttons meanwhile.
    void setPointerCaptured(bool value) noexcept {
        pointerCaptured = value;
    }
    [[nodiscard]] bool isPointerCaptured() const noexcept {
        return pointerCaptured;
    }

    // The UI captures the wheel apart from the pointer, so a camera still zooms over a thing of the world that the person may drag.
    void setScrollCaptured(bool value) noexcept {
        scrollCaptured = value;
    }
    [[nodiscard]] bool isScrollCaptured() const noexcept {
        return scrollCaptured;
    }

    // The fingers of the app, which the touches, the gestures and the mouse that a finger drives follow. A finger that lands on a touch control of the UI belongs to the touch controls until it lifts, wherever it moves, so none of them ever shows it.
    [[nodiscard]] std::span<const Touch> getTouches() const noexcept {
        return touches;
    }
    [[nodiscard]] const Touch* findTouch(std::uint64_t id) const noexcept;

    // The press of the left button of the mouse told as a finger, from the frame it goes down in to the frame it lets go in, or null.
    [[nodiscard]] const Touch* findMousePress() const noexcept {
        return mousePress ? &*mousePress : nullptr;
    }

    // The fingers that landed on a touch control and belong to the touch controls until they lift.
    [[nodiscard]] std::span<const Touch> getControlTouches() const noexcept {
        return controlTouches;
    }
    [[nodiscard]] const Touch* findControlTouch(std::uint64_t id) const noexcept;

    // The areas of the touch controls, in design coordinates, which the UI sets after every frame it draws, so a finger that lands on one from then on belongs to the touch controls.
    void setControlAreas(std::span<const math::Rect2D> areas);
    [[nodiscard]] bool isOnControl(math::Vec2 position) const noexcept;

    [[nodiscard]] const GamepadState& getGamepad(std::size_t index) const noexcept;
    [[nodiscard]] bool isGamepadDown(std::size_t index, GamepadButton button) const noexcept;
    // Whether the button went down or was let go since the last frame. Both hold for a tap that began and ended between two frames and for a button that was let go and pressed again.
    [[nodiscard]] bool isGamepadPressed(std::size_t index, GamepadButton button) const noexcept;
    [[nodiscard]] bool isGamepadReleased(std::size_t index, GamepadButton button) const noexcept;
    [[nodiscard]] float getGamepadAxis(std::size_t index, GamepadAxis axis) const noexcept;
    [[nodiscard]] math::Vec2 getGamepadStick(std::size_t index, GamepadStick stick) const noexcept;

    // How far a gamepad leans from lying flat, read from the gravity that its accelerometer measures, as a vector up to 1 that follows design space like a stick: x grows as its right side goes down and y as its near side goes down, so a ball that rolls with it moves by the vector times gravity. It is zero while the accelerometer of the gamepad does not run.
    [[nodiscard]] math::Vec2 getGamepadTilt(std::size_t index) const noexcept;

    // Changes the settings that the value names until the owner ends or the connection is disconnected, over those that the app and earlier owners set, so the settings added last answer for each one and the ones before answer again once they end. The setters of the app stay beside them, and their values answer where no owner changes a setting. Throws `std::invalid_argument` for a number that the setter of its setting refuses.
    core::Connection addSettings(const Settings& value, const core::Lifetime& owner);

    // The value of the settings added last that name a setting, or none while the value of the app answers.
    template <typename Value> [[nodiscard]] std::optional<Value> findSetting(std::optional<Value> Settings::* setting) const {
        const std::shared_ptr<const Settings> newest = settings.findLast([setting](const Settings& added) { return (added.*setting).has_value(); });
        return newest != nullptr ? (*newest).*setting : std::nullopt;
    }

    // Calls the function with each of the settings that owners added and that last, in the order they were added.
    void forEachSettings(const std::function<void(const Settings& added)>& function) const;

    // Takes a dead zone from 0 to below 1 and throws `std::invalid_argument` for any other value.
    void setGamepadDeadZone(float value);
    [[nodiscard]] float getGamepadDeadZone() const {
        return findSetting(&Settings::gamepadDeadZone).value_or(deadzone);
    }

    // Multiplies every scroll of the wheels and the trackpads before the app and the UI see it, 1 by default. Throws `std::invalid_argument` for a value that is not positive and finite.
    void setScrollSpeed(float value);
    [[nodiscard]] float getScrollSpeed() const {
        return findSetting(&Settings::scrollSpeed).value_or(scrollSpeed);
    }

    // Whether each frame reads the fingers where they are at its own time, on a platform that hands the touches over between the frames, as the app sets it or as an owner that added settings asks. Without it, every touch reaches the app at once.
    void setTouchResampling(bool value) noexcept {
        touchResampling = value;
    }
    [[nodiscard]] bool isTouchResampling() const {
        return findSetting(&Settings::touchResampling).value_or(touchResampling);
    }

    [[nodiscard]] InputDevice getLastDevice() const noexcept {
        return lastDevice;
    }

    // Takes a device that a plugin added, with every control at 0, which `haylen.input.Devices` does in the stage `haylen.stage.input`.
    void addDevice(DeviceState device);
    void removeDevice(HaylenHandle id) noexcept;

    // Keeps the values of the frame as the values of the frame before and takes the values that the plugin of the device wrote, one for each control.
    void updateDevice(HaylenHandle id, std::span<const math::Vec4> values) noexcept;

    [[nodiscard]] std::span<const DeviceState> getDevices() const noexcept {
        return devices;
    }
    [[nodiscard]] const DeviceState* findDevice(HaylenHandle id) const noexcept;

    // The value of the control that a path names, such as `<wheel>/steer`, on the device of its layout whose value lies farthest from 0, or nothing while no device of the layout has the control. Throws `std::invalid_argument` for a path of another form.
    [[nodiscard]] std::optional<ControlValue> findControl(std::string_view path) const;

    // Whether the control that a path names is down on a device of its layout, became down in the frame or was let go in the frame. Throws `std::invalid_argument` for a path of another form.
    [[nodiscard]] bool isControlDown(std::string_view path) const;
    [[nodiscard]] bool isControlPressed(std::string_view path) const;
    [[nodiscard]] bool isControlReleased(std::string_view path) const;

    // The actions that systems with bindings of their own read for the app, which every action map reads in place of the bindings that they stand in for.
    [[nodiscard]] ActionSources& getActionSources() noexcept {
        return actionSources;
    }
    [[nodiscard]] const ActionSources& getActionSources() const noexcept {
        return actionSources;
    }

    // The triggers that plugins add, which the action maps ask for the presses of the actions that name them.
    [[nodiscard]] Triggers& getTriggers() noexcept {
        return triggers;
    }
    [[nodiscard]] const Triggers& getTriggers() const noexcept {
        return triggers;
    }

    // The mappings that plugins and the app add, which tell how gamepads label their face buttons from their USB ids.
    [[nodiscard]] GamepadMappings& getGamepadMappings() noexcept {
        return gamepadMappings;
    }
    [[nodiscard]] const GamepadMappings& getGamepadMappings() const noexcept {
        return gamepadMappings;
    }

    // The filters that take input as it arrives, before this state, the UI and the app read it.
    [[nodiscard]] Filters& getFilters() noexcept {
        return filters;
    }

    // The sets of the glyphs that prompts show for the controls.
    [[nodiscard]] GlyphSets& getGlyphSets() noexcept {
        return glyphSets;
    }

    // Returns the path of the image asset of the glyph of a control, with the labels and the name of the gamepad, from 1, whose control the prompt shows, or an empty text when no set has one. Throws `std::invalid_argument` for a binding that names no control and a gamepad beyond the players.
    [[nodiscard]] std::string findGlyph(std::string_view binding, std::uint32_t gamepad);

    // The recognizers that turn the input of each frame into gestures.
    [[nodiscard]] Recognizers& getRecognizers() noexcept {
        return recognizers;
    }
    [[nodiscard]] const Recognizers& getRecognizers() const noexcept {
        return recognizers;
    }

    // Whether a key, a mouse button, a finger, a button of a gamepad or a finger on its touchpad is held or let go in the frame, or a stick or a trigger leans past the dead zone or comes back from it, so the frame carries input that the app reads even without an event, such as a long press or a stick held to one side.
    [[nodiscard]] bool isActive() const noexcept;

  private:
    // What the devices of a layout hold in one control, in the frame and in the frame before it.
    struct ControlReading {
        std::optional<ControlValue> value;
        bool down = false;
        bool wasDown = false;
    };

    struct DisplayScroll {
        std::string display;
        math::Vec2 scroll{};
    };

    static const GamepadState kDisconnectedGamepad;

    static void requireGamepadDeadZone(float value);
    static void requireScrollSpeed(float value);

    core::Signal<const platform::Event&> listeners;

    [[nodiscard]] static std::size_t keyIndex(Key key) noexcept;
    [[nodiscard]] static std::size_t buttonIndex(MouseButton button) noexcept;
    [[nodiscard]] static float applyDeadZone(float value, float threshold) noexcept;

    void handleTouches(const platform::Event& event, const graphics::Viewport& viewport);
    void addDisplayScroll(const std::string& display, math::Vec2 scroll);
    [[nodiscard]] Touch* findActiveTouch(std::uint64_t id) noexcept;
    [[nodiscard]] static Touch land(std::uint64_t id, math::Vec2 position, const platform::Event& event) noexcept;
    static void follow(Touch& touch, math::Vec2 position, const platform::Event& event) noexcept;
    static void lift(Touch& touch, TouchPhase phase) noexcept;
    static void settle(Touch& touch) noexcept;

    // Moves the places of a finger to where they lie after the window changed.
    static void place(Touch& touch, const graphics::Viewport& previous, const graphics::Viewport& viewport) noexcept;
    void findPresses(std::size_t index) noexcept;
    void hideButtons(std::size_t index) noexcept;
    [[nodiscard]] bool hasGamepadPress(std::size_t index) const noexcept;
    [[nodiscard]] bool isGamepadActive(std::size_t index) const noexcept;
    [[nodiscard]] static bool isDeviceActive(const DeviceState& device) noexcept;
    [[nodiscard]] ControlReading readControl(std::string_view path) const;

    std::bitset<Controls::kKeyCount> keysDown;
    std::bitset<Controls::kKeyCount> keysPressed;
    std::bitset<Controls::kKeyCount> keysReleased;
    std::bitset<Controls::kMouseButtonCount> mouseDown;
    std::bitset<Controls::kMouseButtonCount> mousePressed;
    std::bitset<Controls::kMouseButtonCount> mouseReleased;
    std::vector<char32_t> text;
    std::vector<Touch> touches;
    std::vector<Touch> controlTouches;
    std::optional<Touch> mousePress;
    std::vector<math::Rect2D> controlAreas;
    std::array<GamepadState, kMaxGamepads> gamepads{};
    std::array<GamepadState, kMaxGamepads> previousGamepads{};
    std::array<std::bitset<Controls::kGamepadButtonCount>, kMaxGamepads> pressedButtons{};
    std::array<std::bitset<Controls::kGamepadButtonCount>, kMaxGamepads> hiddenButtons{};
    KeyModifiers modifiers{};
    math::Vec2 mousePosition{};
    math::Vec2 mouseFramebufferPosition{};
    math::Vec2 mouseDelta{};
    math::Vec2 mouseRawDelta{};
    math::Vec2 mouseScroll{};
    float rotary = 0.0F;
    std::vector<DisplayScroll> displayScrolls;
    std::vector<DeviceState> devices;
    ActionSources actionSources;
    Triggers triggers;
    GamepadMappings gamepadMappings;
    Filters filters;
    Recognizers recognizers;
    GlyphSets glyphSets;
    core::OwnedList<const Settings> settings;
    float deadzone = 0.2F;
    float scrollSpeed = 1.0F;
    bool touchResampling = true;
    float frameSeconds = 0.0F;
    bool mouseInside = false;
    bool mouseReported = true;
    bool pointerCaptured = false;
    bool scrollCaptured = false;
    InputDevice lastDevice = InputDevice::KeyboardMouse;
};

} // namespace haylen::input
