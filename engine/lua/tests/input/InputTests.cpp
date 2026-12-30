#include <gtest/gtest.h>

#include <lua.hpp>

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Names.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/ActionMapsClient.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/DeviceProvider.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/SystemInfo.hpp"
#include "support/LuaFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::lua::input {

class InputTest : public ::testing::Test {
  protected:
    // Pedals that a plugin adds, which record the strength of the low motor of every rumble that reaches them.
    class Pedals final : public haylen::input::DeviceProvider {
      public:
        void rumble(const haylen::platform::Rumble& rumble) override {
            rumbles.push_back(rumble.low);
        }

        std::vector<float> rumbles;
    };

    [[nodiscard]] static haylen::platform::Event makeKeyEvent(haylen::platform::Event::Type type, haylen::input::Key key) {
        return {.type = type, .key = key, .modifiers = {.shift = true}};
    }

    [[nodiscard]] static haylen::platform::Event makeMouseEvent(haylen::platform::Event::Type type, haylen::math::Vec2 position, haylen::input::MouseButton button = haylen::input::MouseButton::Left) {
        return {.type = type, .mouseButton = button, .position = position};
    }

    [[nodiscard]] static haylen::platform::Event makeTouchEvent(haylen::platform::Event::Type type, haylen::math::Vec2 position) {
        haylen::platform::Event event{.type = type, .touchCount = 1};
        event.touches[0] = {.id = 7, .position = position, .changed = true};
        return event;
    }

    // A method of a plugin that keeps the action map of a script by a handle of its own.
    static int keepMap(lua_State* L) {
        const auto maps = Runtime::getEngine(L).getClient<haylen::input::ActionMapsClient>();
        lua_pushinteger(L, static_cast<lua_Integer>(maps.fromInstance(ContractValues::readInstance(L, 1), 0)));
        return 1;
    }

    // A method of a plugin that hands out the action map of its handle.
    static int giveMap(lua_State* L) {
        const auto maps = Runtime::getEngine(L).getClient<haylen::input::ActionMapsClient>();
        ContractValues::pushInstance(L, maps.getInstance(static_cast<HaylenHandle>(luaL_checkinteger(L, 1))));
        return 1;
    }

    void SetUp() override {
        fixture.runLua("input = require('haylen.input')");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

TEST_F(InputTest, ReadsKeyboardState) {
    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::Space));
    engine.handleEvent({.type = haylen::platform::Event::Type::Character, .character = U'é'});
    EXPECT_EQ(lua("return input.keyDown('space') and input.keyPressed('space') and input.anyKeyPressed()"), "true");
    EXPECT_EQ(lua("return input.modifiers().shift and not input.modifiers().control"), "true");
    EXPECT_EQ(lua("return input.text()"), "é");
    EXPECT_EQ(lua("return input.lastDevice()"), "keyboardMouse");

    fixture.frames(1);
    EXPECT_EQ(lua("return input.keyDown('space') and not input.keyPressed('space')"), "true");
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyUp, haylen::input::Key::Space));
    EXPECT_EQ(lua("return input.keyReleased('space') and not input.keyDown('space')"), "true");
    EXPECT_NE(lua("return input.keyDown('hyperspace')").find("error: "), std::string::npos);
}

// The scroll of a display that a plugin provides, such as a pan of the car display of CarPlay, adds up apart from the scroll of the window, and its keys join the keyboard.
TEST_F(InputTest, ReadsTheInputOfADisplayOfAPluginApartFromTheWindow) {
    haylen::core::Engine& engine = fixture.engine();
    fixture.frames(1);
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseScroll, .scroll = {0.0F, 80.0F}, .preciseScroll = true, .display = "maps.car"});
    engine.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::Up, .display = "maps.car"});
    EXPECT_EQ(lua("local x, y = input.mouseScroll() return x .. ',' .. y"), "0.0,0.0");
    EXPECT_EQ(lua("local x, y = input.mouseScroll('maps.car') return x .. ',' .. y"), "0.0,2.0");
    EXPECT_EQ(lua("local x, y = input.mouseScroll('maps.other') return x .. ',' .. y"), "0.0,0.0");
    EXPECT_EQ(lua("return input.keyDown('up')"), "true");
}

TEST_F(InputTest, ReadsMouseInDesignCoordinates) {
    haylen::core::Engine& engine = fixture.engine();
    fixture.device().resize({960.0F, 540.0F});
    fixture.frames(1);

    // The pointer arrives without moving, and moves from there.
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, {60.0F, 30.0F}));
    EXPECT_EQ(lua("local x, y = input.mouseDelta() return x .. ',' .. y"), "0.0,0.0");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, {100.0F, 50.0F}));
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, {100.0F, 50.0F}, haylen::input::MouseButton::Right));
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseScroll, .scroll = {0.0F, -2.0F}});
    EXPECT_EQ(lua("local x, y = input.mousePosition() return x .. ',' .. y"), "200.0,100.0");
    EXPECT_EQ(lua("local x, y = input.mouseDelta() return x .. ',' .. y"), "80.0,40.0");
    EXPECT_EQ(lua("local x, y = input.mouseScroll() return x .. ',' .. y"), "0.0,-2.0");
    EXPECT_EQ(lua("return input.mouseDown('right') and input.mousePressed('right') and not input.mouseDown()"), "true");
    EXPECT_EQ(lua("return input.mouseInside()"), "true");

    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseUp, {100.0F, 50.0F}, haylen::input::MouseButton::Right));
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseLeave});
    EXPECT_EQ(lua("return input.mouseReleased('right') and not input.mouseInside()"), "true");
}

// The raw movement of a locked mouse keeps the counts of the device, while the movement follows the design.
TEST_F(InputTest, ReadsTheRawMovementOfALockedMouse) {
    haylen::core::Engine& engine = fixture.engine();
    fixture.device().resize({960.0F, 540.0F});
    fixture.frames(1);

    engine.handleEvent({.type = haylen::platform::Event::Type::MouseMove, .position = {60.0F, 30.0F}, .delta = {6.0F, 3.0F}, .rawDelta = {5.0F, -2.0F}});
    EXPECT_EQ(lua("local x, y = input.mouseDelta() return x .. ',' .. y"), "12.0,6.0");
    EXPECT_EQ(lua("local x, y = input.mouseDelta({raw = true}) return x .. ',' .. y"), "5.0,-2.0");
    EXPECT_NE(lua("input.mouseDelta({rawest = true})").find("Unknown option \"rawest\"."), std::string::npos);
}

TEST_F(InputTest, TracksTouches) {
    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {100.0F, 200.0F}));
    EXPECT_EQ(lua("local t = input.touches()[1] return t.id .. ' ' .. t.x .. ' ' .. t.phase"), "7 100.0 began");
    EXPECT_EQ(lua("return input.lastDevice()"), "touch");

    fixture.frames(1);
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, {130.0F, 200.0F}));
    EXPECT_EQ(lua("local t = input.touches()[1] return t.deltaX .. ' ' .. t.startX .. ' ' .. t.phase .. ' ' .. tostring(t.duration > 0)"), "30.0 100.0 moved true");

    // A window that changes moves the place of a finger that keeps still, which reports again as it moves.
    EXPECT_EQ(lua("return tostring(input.touches()[1].reported)"), "true");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, {60.0F, 30.0F}));
    EXPECT_EQ(lua("return tostring(input.mouseReported())"), "true");
    fixture.device().resize({540.0F, 960.0F});
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.touches()[1].reported) .. ' ' .. tostring(input.mouseReported())"), "false false");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, {130.0F, 200.0F}));
    EXPECT_EQ(lua("local t = input.touches()[1] return tostring(t.reported) .. ' ' .. t.deltaX .. ' ' .. tostring(input.mouseReported())"), "true 0.0 false");

    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchEnded, {130.0F, 200.0F}));
    EXPECT_EQ(lua("return input.touches()[1].phase"), "ended");
    fixture.frames(1);
    EXPECT_EQ(lua("return #input.touches()"), "0");
}

// A filter takes the keys it answers before the state of the input and the listeners of the app read them, and its connection removes it.
TEST_F(InputTest, FiltersTheInputBeforeTheAppReadsIt) {
    haylen::core::Engine& engine = fixture.engine();
    // clang-format off
    lua(R"(
        heard = {}
        filtered = {}
        input.on('keyDown', function(event) heard[#heard + 1] = event.key end)
        filter = input.addFilter(function(event)
            filtered[#filtered + 1] = event.type .. ' ' .. event.key
            return event.key == 'f1'
        end)
    )");
    // clang-format on
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::F1));
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::A));
    EXPECT_EQ(lua("return tostring(input.keyDown('f1')) .. ' ' .. tostring(input.keyDown('a'))"), "false true");

    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyUp, haylen::input::Key::F1));
    lua("filter:disconnect()");
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::F1));
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(filtered, ', ') .. ' | ' .. table.concat(heard, ', ')"), "keyDown f1, keyDown a, keyUp f1 | a, f1");
    EXPECT_NE(lua("input.addFilter(5)").find("error: "), std::string::npos);
}

// A recognizer of the app emits its gestures from the input of each frame, which `input.gestures` lists in that frame, and each type of gesture belongs to one recognizer.
TEST_F(InputTest, RecognizesTheGesturesOfTheApp) {
    haylen::core::Engine& engine = fixture.engine();
    // clang-format off
    lua(R"(
        shake = input.addRecognizer({'shake'}, function(dt)
            if input.keyPressed('s') then
                input.emitGesture({type = 'shake', x = 10, y = 20, scale = 2})
            end
        end)
    )");
    // clang-format on
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::S));
    fixture.frames(1);
    EXPECT_EQ(lua("local list = input.gestures() return #list .. ' ' .. list[1].type .. ' ' .. list[1].x .. ' ' .. list[1].scale"), "1 shake 10.0 2.0");
    fixture.frames(1);
    EXPECT_EQ(lua("return #input.gestures()"), "0");

    EXPECT_NE(lua("input.addRecognizer({'tap'}, function() end)").find("The gesture type \"tap\" belongs to another recognizer already."), std::string::npos);
    EXPECT_NE(lua("input.addRecognizer({'Shake'}, function() end)").find("must be a word in camel case"), std::string::npos);
    EXPECT_NE(lua("input.emitGesture({type = 'circle'})").find("No recognizer emits gestures of the type \"circle\"."), std::string::npos);
    EXPECT_NE(lua("input.emitGesture({type = 'shake', size = 1})").find("Unknown option \"size\"."), std::string::npos);
    lua("shake:disconnect()");
    EXPECT_NE(lua("input.emitGesture({type = 'shake'})").find("No recognizer emits"), std::string::npos);
}

// A set of glyphs of the app answers the pictures of the controls that it knows, with the labels of the gamepad that the prompt names.
TEST_F(InputTest, FindsTheGlyphsOfTheControls) {
    fixture.device().setGamepad(1, {.connected = true, .name = "Pad", .labels = haylen::platform::GamepadLabels::Shapes});
    fixture.frames(1);
    // clang-format off
    lua(R"(
        pads = input.addGlyphSet(function(request)
            if request.binding == 'button:south' then
                return 'glyphs/' .. request.labels .. '/south-' .. request.gamepad .. '.png'
            end
        end)
    )");
    // clang-format on
    EXPECT_EQ(lua("return input.glyph('button:south', {gamepad = 2})"), "glyphs/shapes/south-2.png");
    EXPECT_EQ(lua("return tostring(input.glyph('key:space'))"), "nil");
    EXPECT_NE(lua("input.glyph('button:jump')").find("The input binding \"button:jump\" is invalid."), std::string::npos);
    EXPECT_NE(lua("input.glyph('key:space', {pad = 1})").find("Unknown option \"pad\"."), std::string::npos);
    lua("pads:disconnect()");
    EXPECT_EQ(lua("return tostring(input.glyph('button:south', {gamepad = 2}))"), "nil");
}

// The actions take triggers and contexts from Lua: a hold presses its action once the key stayed down, and the context that is enabled with a higher priority takes the key from the other one.
TEST_F(InputTest, ActionsTakeTriggersAndContexts) {
    haylen::core::Engine& engine = fixture.engine();
    // clang-format off
    lua(R"(
        input.setContext('driving', {priority = 10, enabled = false})
        input.defineAction({name = 'jump', type = 'button', bindings = {'key:space'}})
        input.defineAction({name = 'charge', type = 'button', bindings = {'key:space'}, trigger = {type = 'hold', seconds = 0.05}})
        input.defineAction({name = 'brake', type = 'button', bindings = {'key:space'}, context = 'driving'})
    )");
    // clang-format on
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::Space));
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.down('jump')) .. ' ' .. tostring(input.down('brake'))"), "true false");
    fixture.frames(10);
    EXPECT_EQ(lua("return tostring(input.down('charge'))"), "true");

    lua("input.setContext('driving', {priority = 10})");
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyUp, haylen::input::Key::Space));
    fixture.frames(1);
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::Space));
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.down('jump')) .. ' ' .. tostring(input.down('brake'))"), "false true");
    EXPECT_EQ(lua("local list = input.contexts() return list[1].name .. ' ' .. list[1].priority .. ' ' .. tostring(list[1].enabled)"), "driving 10 true");
    EXPECT_NE(lua("input.removeContext('driving')").find("still holds the action \"brake\""), std::string::npos);
    EXPECT_NE(lua("input.setContext('driving', {order = 1})").find("Unknown option \"order\"."), std::string::npos);
}

// Two users pair with two gamepads, each reads the presses of its own gamepad alone, and each hears when its gamepad leaves and comes back.
TEST_F(InputTest, PairsTwoUsersWithTwoGamepads) {
    fixture.device().setGamepad(0, {.connected = true});
    fixture.device().setGamepad(1, {.connected = true});
    fixture.frames(1);
    // clang-format off
    lua(R"(
        heard = {}
        require('haylen.events').on('userDeviceLost', function(event) heard[#heard + 1] = 'lost ' .. event.user .. ' ' .. event.gamepad end)
        require('haylen.events').on('userDeviceRegained', function(event) heard[#heard + 1] = 'regained ' .. event.user .. ' ' .. event.gamepad end)
        document = {actions = {{name = 'jump', type = 'button', bindings = {'button:south'}}}}
        first = input.addUser({gamepad = 1, actions = document})
        second = input.addUser({gamepad = 2, actions = document})
    )");
    // clang-format on
    haylen::input::GamepadState pad{.connected = true};
    pad.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = true;
    fixture.device().setGamepad(1, pad);
    fixture.frames(1);

    const std::string number = lua("return second.id");
    EXPECT_EQ(lua("return tostring(first.actions:pressed('jump')) .. ' ' .. tostring(second.actions:pressed('jump'))"), "false true");
    EXPECT_EQ(lua("return #input.users() .. ' ' .. input.gamepadUser(2).id .. ' ' .. tostring(input.gamepadUser(3))"), "2 " + number + " nil");
    EXPECT_EQ(lua("return second.devices.gamepad .. ' ' .. tostring(second.devices.keyboard)"), "2 false");
    EXPECT_NE(lua("input.addUser({gamepad = 2})").find("The gamepad 2 is paired with user"), std::string::npos);
    EXPECT_NE(lua("first.devices = {gamepad = 2}").find("The gamepad 2 is paired with user"), std::string::npos);
    EXPECT_NE(lua("input.addUser({gamepads = 2})").find("Unknown option \"gamepads\"."), std::string::npos);

    fixture.device().setGamepad(1, {});
    fixture.frames(2);
    EXPECT_EQ(lua("return second.lost"), "true");
    fixture.device().setGamepad(1, {.connected = true});
    fixture.frames(2);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "lost " + number + " 2, regained " + number + " 2");

    lua("first.devices = {keyboard = true} second:remove()");
    EXPECT_EQ(lua("return tostring(input.gamepadUser(1)) .. ' ' .. #input.users()"), "nil 1");
    EXPECT_NE(lua("return second.lost").find("was removed or its owner ended."), std::string::npos);
}

TEST_F(InputTest, ReadsGamepads) {
    // The engine hides the buttons that are down in its first frame, so the pad presses them after it.
    fixture.frames(1);
    haylen::input::GamepadState pad{.connected = true, .name = "Test Pad"};
    pad.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = true;
    pad.axes[static_cast<std::size_t>(haylen::input::GamepadAxis::LeftX)] = 1.0F;
    pad.axes[static_cast<std::size_t>(haylen::input::GamepadAxis::RightTrigger)] = 0.05F;
    fixture.device().setGamepad(1, pad);
    fixture.frames(1);

    EXPECT_EQ(lua("return input.gamepadConnected(2) and not input.gamepadConnected()"), "true");
    EXPECT_EQ(lua("return input.gamepadName(2)"), "Test Pad");
    EXPECT_EQ(lua("return input.gamepadDown('south', 2) and input.gamepadPressed('south', 2)"), "true");
    EXPECT_EQ(lua("return input.gamepadAxis('leftX', 2) .. ' ' .. input.gamepadAxis('rightTrigger', 2)"), "1.0 0.0");
    EXPECT_EQ(lua("local x, y = input.gamepadStick('left', 2) return x .. ',' .. y"), "1.0,0.0");
    EXPECT_EQ(lua("return input.lastDevice()"), "gamepad");

    lua("input.setGamepadDeadZone(0)");
    fixture.frames(1);
    EXPECT_EQ(lua("return input.gamepadAxis('rightTrigger', 2) > 0"), "true");

    pad.buttons.fill(false);
    fixture.device().setGamepad(1, pad);
    fixture.frames(1);
    EXPECT_EQ(lua("return input.gamepadReleased('south', 2)"), "true");
    EXPECT_NE(lua("return input.gamepadDown('south', 9)").find("gamepad index out of range"), std::string::npos);
    EXPECT_NE(lua("return input.gamepadStick('middle')").find("unknown value 'middle'"), std::string::npos);
}

TEST_F(InputTest, MapsActionsFromEveryDevice) {
    // clang-format off
    lua(R"(
        input.loadActions({actions = {
            {name = 'jump', type = 'button', bindings = {'key:space', 'button:south', 'virtual:jump'}},
            {name = 'throttle', type = 'axis', positive = {'key:w'}, negative = {'key:s'}},
            {name = 'move', type = 'vector', up = {'key:up'}, down = {'key:down'}, left = {'key:left'}, right = {'key:right'}, bindings = {'virtualStick:move'}},
        }})
    )");
    // clang-format on
    EXPECT_EQ(lua("return table.concat(input.actionNames(), ',')"), "jump,throttle,move");

    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::W));
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::Right));
    fixture.frames(1);
    EXPECT_EQ(lua("return input.value('throttle')"), "1.0");
    EXPECT_EQ(lua("local x, y = input.vector('move') return x .. ',' .. y"), "1.0,0.0");
    EXPECT_EQ(lua("return input.down('jump')"), "false");

    lua("input.setVirtualButton('jump', true)");
    fixture.frames(1);
    EXPECT_EQ(lua("return input.down('jump') and input.pressed('jump')"), "true");
    lua("input.setVirtualButton('jump', false)");
    fixture.frames(1);
    EXPECT_EQ(lua("return input.released('jump')"), "true");

    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyUp, haylen::input::Key::Right));
    lua("input.setVirtualStick('move', 0, -1)");
    fixture.frames(1);
    EXPECT_EQ(lua("local x, y = input.vector('move') return x .. ',' .. y"), "0.0,-1.0");
    lua("input.clearVirtual()");
    fixture.frames(1);
    EXPECT_EQ(lua("local x, y = input.vector('move') return x .. ',' .. y"), "0.0,0.0");

    EXPECT_EQ(lua("return input.saveActions().actions[1].bindings[2]"), "button:south");
    EXPECT_EQ(lua("return input.down('unknown')"), "false");
    EXPECT_NE(lua("input.loadActions({actions = {{name = 'x', type = 'button', bindings = {'key:nope'}}}})").find("The input binding \"key:nope\" is invalid."), std::string::npos);
    EXPECT_NE(lua("input.loadActions({actions = {{name = 'x', type = 'trigger'}}})").find("The type of an action must be \"button\", \"axis\" or \"vector\", not \"trigger\"."), std::string::npos);
}

TEST(InputAssetsTest, LoadsActionsFromAssets) {
    test::LuaFixture fixture({{"content/input.json", R"({"actions": [{"name": "fire", "type": "button", "bindings": ["mouse:left"]}]})"}});
    EXPECT_EQ(fixture.lua("local input = require('haylen.input') input.loadActions('input.json') return input.actionNames()[1]"), "fire");
}

TEST_F(InputTest, DeliversInputToListenersInDesignCoordinates) {
    fixture.device().resize({960.0F, 540.0F});
    fixture.frames(1);
    lua("events = {} for _, kind in ipairs({'keyDown', 'character', 'mouseDown', 'mouseScroll', 'touchBegan', 'mouseLeave', 'mouseMove'}) do input.on(kind, function(e) events[#events + 1] = e end) end");
    fixture.frames(1);

    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::A));
    engine.handleEvent({.type = haylen::platform::Event::Type::Character, .character = U'a'});
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, {10.0F, 20.0F}));
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseScroll, .scroll = {1.0F, 0.0F}});
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {5.0F, 5.0F}));
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseLeave});
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseMove, .modifiers = {.control = true, .alt = true}, .position = {30.0F, 40.0F}, .delta = {3.0F, -4.0F}});
    fixture.frames(1);

    EXPECT_EQ(lua("return events[1].type .. ' ' .. events[1].key .. ' ' .. tostring(events[1]['repeat'])"), "keyDown a false");
    EXPECT_EQ(lua("local m = events[1].modifiers return tostring(m.shift) .. tostring(m.control) .. tostring(m.alt) .. tostring(m.super)"), "truefalsefalsefalse");
    EXPECT_EQ(lua("return events[2].character"), "a");
    EXPECT_EQ(lua("return events[3].type .. ' ' .. events[3].button .. ' ' .. events[3].x .. ',' .. events[3].y"), "mouseDown left 20.0,40.0");
    EXPECT_EQ(lua("return events[4].scrollX .. ' ' .. tostring(events[4].precise)"), "1.0 false");
    EXPECT_EQ(lua("local t = events[5].touches[1] return t.id .. ' ' .. t.x .. ' ' .. tostring(t.changed)"), "7 10.0 true");
    EXPECT_EQ(lua("return events[6].type .. ' ' .. tostring(events[6].modifiers)"), "mouseLeave nil") << "A change of the focus reaches the bus, not the listeners of the input.";
    EXPECT_EQ(lua("local e = events[7] return e.x .. ',' .. e.y .. ' ' .. e.deltaX .. ',' .. e.deltaY .. ' ' .. tostring(e.button) .. ' ' .. tostring(e.modifiers.control and e.modifiers.alt)"), "60.0,80.0 6.0,-8.0 nil true");
}

// A pen that touches the screen is a touch whose point carries what the pen reports, and a pen that hovers moves the pointer with it.
TEST_F(InputTest, DeliversWhatAPenReports) {
    lua("events = {} for _, kind in ipairs({'touchBegan', 'mouseMove', 'mouseLeave'}) do input.on(kind, function(e) events[#events + 1] = e end) end");
    fixture.frames(1);

    haylen::core::Engine& engine = fixture.engine();
    const haylen::platform::Pen pen{.pressure = 0.5F, .tilt = {0.25F, -0.5F}, .rotation = 1.0F};
    haylen::platform::Event stroke = makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {5.0F, 5.0F});
    stroke.touches[0].fromPen = true;
    stroke.touches[0].pen = pen;
    engine.handleEvent(stroke);
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseMove, .fromPen = true, .pen = pen, .position = {30.0F, 40.0F}});
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseLeave, .fromPen = true, .pen = pen});
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, {10.0F, 10.0F}));
    fixture.frames(1);

    EXPECT_EQ(lua("local p = events[1].touches[1].pen return p.pressure .. ' ' .. p.tiltX .. ' ' .. p.tiltY .. ' ' .. p.rotation"), "0.5 0.25 -0.5 1.0");
    EXPECT_EQ(lua("local e = events[2] return e.type .. ' ' .. e.pen.pressure .. ' ' .. e.pen.tiltX"), "mouseMove 0.5 0.25");
    EXPECT_EQ(lua("return events[3].type .. ' ' .. events[3].pen.rotation"), "mouseLeave 1.0");
    EXPECT_EQ(lua("return tostring(events[4].pen)"), "nil") << "The mouse and fingers carry no pen.";
}

// A scene hears the input it listens to only while it takes input, so the scene under another scene hears nothing until that one leaves, and what the leaving scene listened to ends with it.
TEST_F(InputTest, ScenesHearInputOnlyWhileTheyAreOnTop) {
    // clang-format off
    lua(R"(
        heard = {}
        local function listening(name)
            return {enter = function(self) input.on('keyDown', function(event) heard[#heard + 1] = name .. ' ' .. event.key end, {owner = self}) end}
        end
        scenes = require('haylen.scene')
        game, menu = listening('game'), listening('menu')
        scenes.push(game)
    )");
    // clang-format on
    fixture.frames(1);

    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::A));
    fixture.frames(1);
    lua("scenes.push(menu)");
    fixture.frames(1);
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::B));
    fixture.frames(1);
    lua("scenes.pop()");
    fixture.frames(1);
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::C));
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "game a, menu b, game c");
}

// A listener without an owner hears input while the game runs, an owner hears it in the pause states of its process mode, and a listener stops once its connection is removed.
TEST_F(InputTest, FollowsTheProcessModeOfTheOwnerAndItsConnection) {
    // clang-format off
    lua(R"(
        heard = {}
        loose = input.on('keyDown', function(event) heard[#heard + 1] = 'loose ' .. event.key end)
        menu = {processMode = 'whenPaused'}
        input.on('keyDown', function(event) heard[#heard + 1] = 'menu ' .. event.key end, {owner = menu})
    )");
    // clang-format on
    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::A));
    fixture.frames(1);
    engine.setPaused(true);
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::B));
    fixture.frames(1);
    engine.setPaused(false);
    lua("loose:disconnect()");
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::C));
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "loose a, menu b");
}

TEST_F(InputTest, RefusesAKindThatIsNoInput) {
    const std::string message = lua("input.on('resized', function() end)");
    EXPECT_NE(message.find("The input \"resized\" is unknown. Listen to one of \"keyDown\""), std::string::npos) << message;
}

TEST_F(InputTest, ReadsSingleTouchesAndDeviceSettings) {
    haylen::core::Engine& engine = fixture.engine();
    fixture.device().resize({960.0F, 540.0F});
    fixture.frames(1);
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {100.0F, 200.0F}));
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseMove, {30.0F, 15.0F}));
    EXPECT_EQ(lua("local t = input.findTouch(7) return t.x .. ',' .. t.y .. ' ' .. t.phase .. ' ' .. tostring(input.findTouch(8))"), "200.0,400.0 began nil");
    EXPECT_EQ(lua("local x, y = input.mouseFramebufferPosition() return x .. ',' .. y"), "30.0,15.0");

    EXPECT_EQ(lua("return input.gamepadDeadZone() > 0.19 and input.gamepadDeadZone() < 0.21"), "true");
    EXPECT_EQ(lua("input.setGamepadDeadZone(0.5) return input.gamepadDeadZone()"), "0.5");

    // A trackpad counts forty points as a step of a wheel, and the scroll speed multiplies both kinds.
    EXPECT_EQ(lua("return input.scrollSpeed()"), "1.0");
    lua("input.setScrollSpeed(0.5)");
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseScroll, .scroll = {0.0F, -80.0F}, .preciseScroll = true});
    engine.handleEvent({.type = haylen::platform::Event::Type::MouseScroll, .scroll = {0.0F, 4.0F}});
    EXPECT_EQ(lua("local x, y = input.mouseScroll() return x .. ',' .. y .. ' ' .. input.scrollSpeed()"), "0.0,1.0 0.5");
    EXPECT_NE(lua("input.setScrollSpeed(0)").find("The scroll speed must be a positive number."), std::string::npos);

    EXPECT_EQ(lua("local s = input.gestureSettings() return s.longPressDuration .. ' ' .. s.swipeMinDistance .. ' ' .. tostring(s.mouse)"), "0.5 90.0 true");
    lua("input.setGestureSettings({longPressDuration = 0.75, doubleClickInterval = 0.25, mouse = false})");
    EXPECT_EQ(lua("local s = input.gestureSettings() return s.longPressDuration .. ' ' .. s.tapMaxMovement .. ' ' .. s.doubleClickInterval .. ' ' .. s.doubleClickDistance .. ' ' .. tostring(s.mouse)"), "0.75 24.0 0.25 6.0 false");
}

// The settings that an owner adds lie over those of the app, only for the keys it names, and the app reads what acts now.
TEST_F(InputTest, ChangesTheSettingsOfTheInputForAWhile) {
    lua("change = input.addSettings({scrollSpeed = 2, touchAsMouse = true, gestures = {longPressDuration = 0.25}}, {owner = {}})");
    EXPECT_EQ(lua("return input.scrollSpeed() .. ' ' .. tostring(input.touchAsMouse()) .. ' ' .. tostring(input.mouseAsTouch())"), "2.0 true false");
    lua("input.setScrollSpeed(0.5) input.setGestureSettings({swipeMinDistance = 60})");
    EXPECT_EQ(lua("local s = input.gestureSettings() return input.scrollSpeed() .. ' ' .. s.longPressDuration .. ' ' .. s.swipeMinDistance"), "2.0 0.25 60.0");
    lua("change:disconnect()");
    EXPECT_EQ(lua("local s = input.gestureSettings() return input.scrollSpeed() .. ' ' .. s.longPressDuration .. ' ' .. s.swipeMinDistance"), "0.5 0.5 60.0");
    EXPECT_EQ(lua("change = input.addSettings({touchResampling = false}, {owner = {}}) local during = input.touchResampling() change:disconnect() return tostring(during) .. ' ' .. tostring(input.touchResampling())"), "false true");
    EXPECT_EQ(lua("input.setTouchResampling(false) return tostring(input.touchResampling())"), "false");
    EXPECT_NE(lua("input.addSettings({deadzone = 0.3})").find("Unknown option \"deadzone\"."), std::string::npos);
    EXPECT_NE(lua("input.addSettings({gestures = {hold = 1}})").find("Unknown option \"hold\"."), std::string::npos);
    EXPECT_NE(lua("input.addSettings({gamepadDeadZone = 1})").find("The gamepad dead zone must be at least 0 and below 1."), std::string::npos);
}

TEST_F(InputTest, TurnsTheMouseIntoAFingerAndAFingerIntoTheMouse) {
    haylen::core::Engine& engine = fixture.engine();
    EXPECT_EQ(lua("return tostring(input.mouseAsTouch()) .. ' ' .. tostring(input.touchAsMouse())"), "false false");

    lua("input.setMouseAsTouch(true)");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, {100.0F, 200.0F}));
    EXPECT_EQ(lua("local t = input.touches()[1] return #input.touches() .. ' ' .. t.x .. ' ' .. t.phase .. ' ' .. input.lastDevice() .. ' ' .. tostring(input.mouseDown('left'))"), "1 100.0 began touch false");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseUp, {100.0F, 200.0F}));
    EXPECT_EQ(lua("return input.touches()[1].phase"), "ended");
    fixture.frames(1);

    lua("input.setMouseAsTouch(false) input.setTouchAsMouse(true)");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {300.0F, 150.0F}));
    EXPECT_EQ(lua("local x, y = input.mousePosition() return tostring(input.mousePressed('left')) .. ' ' .. x .. ',' .. y .. ' ' .. #input.touches() .. ' ' .. input.lastDevice()"), "true 300.0,150.0 1 touch");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchEnded, {300.0F, 150.0F}));
    EXPECT_EQ(lua("return tostring(input.mouseReleased('left')) .. ' ' .. tostring(input.mouseInside())"), "true false");
    fixture.frames(1);

    // A finger that lands elsewhere takes the mouse there without a jump.
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {800.0F, 500.0F}));
    EXPECT_EQ(lua("local x, y = input.mouseDelta() return x .. ',' .. y"), "0.0,0.0");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchMoved, {810.0F, 500.0F}));
    EXPECT_EQ(lua("local x, y = input.mouseDelta() return x .. ',' .. y"), "10.0,0.0");
}

TEST_F(InputTest, KeepsAPressOnTheDeviceItStartedAs) {
    haylen::core::Engine& engine = fixture.engine();
    lua("input.setTouchAsMouse(true)");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {300.0F, 150.0F}));
    fixture.frames(1);
    lua("input.setTouchAsMouse(false)");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchEnded, {300.0F, 150.0F}));
    EXPECT_EQ(lua("return tostring(input.mouseDown('left')) .. ' ' .. tostring(input.mouseReleased('left'))"), "false true");
    fixture.frames(1);

    lua("input.setMouseAsTouch(true)");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, {100.0F, 200.0F}));
    fixture.frames(1);
    lua("input.setMouseAsTouch(false)");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseUp, {100.0F, 200.0F}));
    EXPECT_EQ(lua("return input.touches()[1].phase .. ' ' .. tostring(input.mouseReleased('left'))"), "ended false");
    fixture.frames(1);

    // A release whose press came before the emulation stays a release of the mouse.
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseDown, {100.0F, 200.0F}));
    lua("input.setMouseAsTouch(true)");
    engine.handleEvent(makeMouseEvent(haylen::platform::Event::Type::MouseUp, {100.0F, 200.0F}));
    EXPECT_EQ(lua("return tostring(input.mouseDown('left')) .. ' ' .. #input.touches()"), "false 0");
}

TEST_F(InputTest, ForgetsTheEmulatedPressWhenTheWindowLosesTheFocus) {
    haylen::core::Engine& engine = fixture.engine();
    lua("input.setTouchAsMouse(true)");
    engine.handleEvent(makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {300.0F, 150.0F}));
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusGained});
    fixture.frames(1);

    // The finger the platform never ended no longer holds the mouse, so the next finger drives it.
    haylen::platform::Event next = makeTouchEvent(haylen::platform::Event::Type::TouchBegan, {500.0F, 150.0F});
    next.touches[0].id = 8;
    engine.handleEvent(next);
    EXPECT_EQ(lua("local x = input.mousePosition() return tostring(input.mousePressed('left')) .. ' ' .. x"), "true 500.0");
}

TEST(InputAppTest, TakesThePointerDevicesFromTheAppSettings) {
    test::LuaFixture fixture({{"haylen.json", R"({"input": {"mouseAsTouch": true, "touchAsMouse": true}})"}});
    EXPECT_EQ(fixture.lua("local input = require('haylen.input') return tostring(input.mouseAsTouch()) .. ' ' .. tostring(input.touchAsMouse())"), "true true");
}

TEST_F(InputTest, EditsATextFieldTheAppDrawsWithTheNativeTextInput) {
    fixture.device().resize({960.0F, 540.0F});
    fixture.device().setNativeTextInput(true);
    lua("events = {} input.on('textEdited', function(e) events[#events + 1] = e end)");
    fixture.frames(1);

    lua("input.editText({text = 'Ana', x = 100, y = 200, width = 400, height = 60, keyboard = 'email', returnKey = 'done', contentType = 'username', choosing = true, canUndo = true})");
    const std::vector<haylen::platform::TextInput::Field>& published = fixture.device().getPlatformTextInput().getPublished();
    ASSERT_EQ(published.size(), 1U);
    EXPECT_EQ(published[0].id, haylen::input::AppTextField::kField);
    EXPECT_EQ(published[0].text, "Ana");
    EXPECT_EQ(published[0].selectionStart, 3);
    EXPECT_EQ(published[0].bounds, (haylen::math::Rect2D{50.0F, 100.0F, 200.0F, 30.0F}));
    EXPECT_EQ(published[0].options.keyboard, haylen::platform::TextInput::Keyboard::Email);
    EXPECT_EQ(published[0].options.contentType, haylen::platform::TextInput::ContentType::Username);
    EXPECT_TRUE(published[0].options.choosing);
    EXPECT_TRUE(published[0].options.canUndo);
    EXPECT_FALSE(published[0].options.canRedo);
    EXPECT_EQ(lua("return tostring(input.editingText())"), "true");

    // What the user composes reaches the app, and showing it back keeps the native field as it is.
    haylen::platform::Event typed{.type = haylen::platform::Event::Type::TextEdited};
    typed.textEdit = {.field = haylen::input::AppTextField::kField, .revision = published[0].revision, .text = "Ana\xE3\x81\x82", .selectionStart = 4, .selectionEnd = 4, .compositionStart = 3, .compositionEnd = 4};
    fixture.engine().handleEvent(typed);
    fixture.frames(1);
    EXPECT_EQ(lua("local e = events[1] return e.field .. ' ' .. e.text .. ' ' .. e.selectionStart .. ' ' .. e.compositionStart .. ' ' .. e.compositionEnd"), "4294967296 Ana\xE3\x81\x82 4 3 4");
    lua("input.editText({text = events[1].text, selectionStart = 4, x = 100, y = 200, width = 400, height = 60, keyboard = 'email', returnKey = 'done', contentType = 'username', choosing = true, canUndo = true})");
    EXPECT_EQ(published.size(), 1U);
    lua("input.editText({text = '', x = 100, y = 200, width = 400, height = 60})");
    ASSERT_EQ(published.size(), 2U);
    EXPECT_GT(published[1].revision, published[0].revision);

    // One end of the selection makes a caret there.
    lua("input.editText({text = 'abc', selectionStart = 1, x = 100, y = 200, width = 400, height = 60})");
    ASSERT_EQ(published.size(), 3U);
    EXPECT_EQ(published[2].selectionStart, 1);
    EXPECT_EQ(published[2].selectionEnd, 1);
    lua("input.editText({text = 'abc', selectionEnd = 2, x = 100, y = 200, width = 400, height = 60})");
    ASSERT_EQ(published.size(), 4U);
    EXPECT_EQ(published[3].selectionStart, 2);
    EXPECT_EQ(published[3].selectionEnd, 2);

    // Typing over a selection that ran backward leaves a caret, so the app that shows it back keeps the composition going.
    lua("input.editText({text = 'abc', selectionStart = 0, selectionEnd = 2, selectionBackward = true, x = 100, y = 200, width = 400, height = 60})");
    ASSERT_EQ(published.size(), 5U);
    EXPECT_TRUE(published[4].selectionBackward);
    typed.textEdit = {.field = haylen::input::AppTextField::kField, .revision = published[4].revision, .text = "\xE3\x81\x82z", .selectionStart = 1, .selectionEnd = 1, .compositionStart = 0, .compositionEnd = 1};
    fixture.engine().handleEvent(typed);
    fixture.frames(1);
    lua("input.editText({text = events[#events].text, selectionStart = 1, x = 100, y = 200, width = 400, height = 60})");
    EXPECT_EQ(published.size(), 5U);

    lua("input.finishText()");
    EXPECT_FALSE(fixture.device().getPlatformTextInput().isEditing());
    EXPECT_NE(lua("input.editText({text = 'A', selectionStart = 5})").find("The selection of a text field must run from 0 to the length of its text"), std::string::npos);
    EXPECT_NE(lua("input.editText({text = 'A', keyboard = 'emoji'})").find("The option \"keyboard\" of a text field must be \"text\", \"multiline\""), std::string::npos);
    EXPECT_NE(lua("input.editText({})").find("A text field needs its \"text\" as a string."), std::string::npos);
    EXPECT_NE(lua("input.editText({text = 'A', colour = 1})").find("Unknown option \"colour\""), std::string::npos);
}

// The same app edits its field where the platform has a native field, which reports what it did, and where it has none, as on Windows and Linux, from the characters and the keys of the window. It hears the same text, selection and actions, and never the keys.
TEST(InputAppTest, EditsATextFieldTheAppDrawsTheSameWithAndWithoutANativeField) {
    using haylen::platform::Event;
    using haylen::platform::TextInput;
    struct Step {
        TextInput::Edit edit{};
        std::optional<TextInput::Action> action{};
        char32_t character = 0;
        haylen::input::Key key = haylen::input::Key::Unknown;
        haylen::input::KeyModifiers modifiers{};
    };

    // clang-format off
    const auto play = [](bool native) {
        test::LuaFixture fixture;
        fixture.device().setNativeTextInput(native);
        fixture.runLua(R"(
            local input = require('haylen.input')
            heard = {}
            local function show(text, first, last)
                input.editText({text = text, selectionStart = first, selectionEnd = last, width = 400, height = 60})
            end
            input.on('textEdited', function(e)
                heard[#heard + 1] = e.text .. '|' .. e.selectionStart .. '-' .. e.selectionEnd
                show(e.text, e.selectionStart, e.selectionEnd)
            end)
            input.on('textAction', function(e)
                heard[#heard + 1] = e.action
                if e.action == 'submit' then input.finishText() end
            end)
            for _, kind in ipairs({'keyDown', 'keyUp', 'character'}) do
                input.on(kind, function() heard[#heard + 1] = kind end)
            end
            input.defineAction({name = 'weapon', type = 'button', bindings = {'key:digit1'}})
            require('haylen.scene').push({update = function()
                if input.pressed('weapon') then heard[#heard + 1] = 'weapon' end
            end})
            show('', 0, 0)
        )");
        const bool apple = fixture.engine().getSystem().getInfo().os == haylen::platform::SystemInfo::Os::MacOs;
        const haylen::input::KeyModifiers primary{.control = !apple, .super = apple};
        const std::vector<Step> steps{
            {.edit = {.text = "Z", .selectionStart = 1, .selectionEnd = 1}, .character = U'Z'},
            {.edit = {.text = "Z\xC3\xB3", .selectionStart = 2, .selectionEnd = 2}, .character = U'\u00F3'},
            {.edit = {.text = "Z\xC3\xB3!", .selectionStart = 3, .selectionEnd = 3}, .character = U'!'},
            {.edit = {.text = "Z\xC3\xB3", .selectionStart = 2, .selectionEnd = 2}, .key = haylen::input::Key::Backspace},
            {.edit = {.text = "Z\xC3\xB3", .selectionStart = 1, .selectionEnd = 2}, .key = haylen::input::Key::Left, .modifiers = {.shift = true}},
            {.edit = {.text = "Z\xC3\xB3", .selectionStart = 0, .selectionEnd = 2}, .key = haylen::input::Key::Left, .modifiers = {.shift = true}},
            {.edit = {.text = "A", .selectionStart = 1, .selectionEnd = 1}, .character = U'A'},
            {.action = TextInput::Action::Undo, .key = haylen::input::Key::Z, .modifiers = primary},
            {.edit = {.text = "1", .selectionStart = 1, .selectionEnd = 1}, .character = U'1', .key = haylen::input::Key::Digit1},
            {.action = TextInput::Action::Next, .key = haylen::input::Key::Tab},
            {.action = TextInput::Action::Previous, .key = haylen::input::Key::Tab, .modifiers = {.shift = true}},
            {.action = TextInput::Action::Cancel, .key = haylen::input::Key::Escape},
            {.action = TextInput::Action::Submit, .key = haylen::input::Key::Enter},
        };
        // Some systems report the key that types beside the edit of the native field, as every system does beside the character where there is none.
        fixture.frames(2);
        for (const Step& step : steps) {
            const bool typing = step.character != 0;
            const bool pressed = step.key != haylen::input::Key::Unknown && (typing || !native);
            if (pressed) {
                fixture.engine().handleEvent({.type = Event::Type::KeyDown, .key = step.key, .modifiers = step.modifiers});
            }

            if (native) {
                Event event{.type = step.action ? Event::Type::TextAction : Event::Type::TextEdited, .textEdit = step.edit, .textAction = step.action.value_or(TextInput::Action::Submit)};
                event.textEdit.field = haylen::input::AppTextField::kField;
                fixture.engine().handleEvent(event);
            } else if (typing) {
                fixture.engine().handleEvent({.type = Event::Type::Character, .character = step.character});
            }

            fixture.frames(1);
            if (pressed) {
                fixture.engine().handleEvent({.type = Event::Type::KeyUp, .key = step.key, .modifiers = step.modifiers});
            }

            fixture.frames(60);
        }

        return fixture.lua("return table.concat(heard, ' ')");
    };
    // clang-format on
    const std::string native = play(true);
    EXPECT_EQ(native, "Z|1-1 Z\xC3\xB3|2-2 Z\xC3\xB3!|3-3 Z\xC3\xB3|2-2 Z\xC3\xB3|1-2 Z\xC3\xB3|0-2 A|1-1 Z\xC3\xB3|0-2 1|1-1 next previous cancel submit");
    EXPECT_EQ(play(false), native);
}

// An app that only shows back what it hears gets undo and redo for its field, as an edit like any other and never as an action.
TEST_F(InputTest, KeepsTheHistoryOfATextFieldTheAppDraws) {
    using haylen::platform::TextInput;
    fixture.device().setNativeTextInput(true);
    // clang-format off
    lua(R"(
        heard, actions = {}, {}
        function show(text, selectionStart, options)
            local field = {text = text, selectionStart = selectionStart, width = 400, height = 60}
            for key, value in pairs(options or {}) do field[key] = value end
            input.editText(field)
        end
        input.on('textEdited', function(e) heard[#heard + 1] = e.text .. '|' .. e.selectionStart show(e.text, e.selectionStart) end)
        input.on('textAction', function(e) actions[#actions + 1] = e.action end)
        show('Ana')
    )");
    const std::vector<TextInput::Field>& published = fixture.device().getPlatformTextInput().getPublished();
    const auto type = [this, &published](std::string text, int caret, int compositionStart = -1, int compositionEnd = -1) {
        haylen::platform::Event typed{.type = haylen::platform::Event::Type::TextEdited};
        typed.textEdit = {.field = haylen::input::AppTextField::kField, .revision = published.back().revision, .text = std::move(text), .selectionStart = caret, .selectionEnd = caret, .compositionStart = compositionStart, .compositionEnd = compositionEnd};
        fixture.engine().handleEvent(typed);
        fixture.frames(60);
    };
    const auto act = [this](TextInput::Action action) {
        fixture.engine().handleEvent({.type = haylen::platform::Event::Type::TextAction, .textEdit = {.field = haylen::input::AppTextField::kField}, .textAction = action});
        fixture.frames(1);
        return lua("return heard[#heard] .. ' ' .. #heard .. ' ' .. #actions");
    };
    // clang-format on
    EXPECT_FALSE(published.back().options.canUndo);

    // The words that an input method composes are one step, whatever they were meanwhile.
    type("Ana B", 5);
    EXPECT_TRUE(published.back().options.canUndo);
    const std::size_t before = published.size();
    type("Ana B\xE3\x81\x82", 6, 5, 6);
    type("Ana B\xE3\x81\x84\xE3\x81\x86", 7, 5, 7);
    EXPECT_EQ(published.size(), before) << "Nothing disturbs the composition.";
    type("Ana B\xE4\xBA\x9C", 6);

    const std::uint64_t revision = published.back().revision;
    EXPECT_EQ(act(TextInput::Action::Undo), "Ana B|5 5 0");
    EXPECT_EQ(published.back().text, "Ana B");
    EXPECT_GT(published.back().revision, revision) << "The native field takes the text of the step.";
    EXPECT_TRUE(published.back().options.canRedo);
    EXPECT_EQ(act(TextInput::Action::Undo), "Ana|3 6 0");
    EXPECT_FALSE(published.back().options.canUndo);
    EXPECT_EQ(act(TextInput::Action::Undo), "Ana|3 6 0") << "Without a step nothing reaches the app.";
    EXPECT_EQ(act(TextInput::Action::Redo), "Ana B|5 7 0");

    // The text of another field that the app draws never takes back the one before.
    lua("show('Bob')");
    EXPECT_FALSE(published.back().options.canUndo);
    EXPECT_EQ(act(TextInput::Action::Undo), "Ana B|5 7 0");

    // An app that names what it can undo keeps its own history and hears the actions.
    lua("show('Bob', 3, {canUndo = false})");
    EXPECT_EQ(act(TextInput::Action::Undo), "Ana B|5 7 1");
    EXPECT_EQ(published.back().text, "Bob");
}

// The command that the person picks in the edit menu of the system reaches the app with its field.
TEST_F(InputTest, HandsTheAppTheCommandsOfTheEditMenu) {
    lua("commands = {} input.on('textCommand', function(e) commands[#commands + 1] = e.field .. ' ' .. e.command end)");
    fixture.frames(1);

    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::TextCommand, .textEdit = {.field = haylen::input::AppTextField::kField}, .textCommand = haylen::platform::TextInput::EditCommand::SelectAll});
    fixture.frames(1);

    EXPECT_EQ(lua("return table.concat(commands, ',')"), "4294967296 selectAll");
}

// A value that the system fills into a field of a form reaches the app whole, with the field it fills, also for a field that was not editing.
TEST_F(InputTest, HandsTheAppTheValuesThatTheSystemFillsIn) {
    lua("filled = {} input.on('textAutofilled', function(e) filled[#filled + 1] = e.field .. ' ' .. e.text end)");
    fixture.frames(1);

    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::TextAutofilled, .textEdit = {.field = 12, .text = "ana@example.com"}});
    fixture.frames(1);

    EXPECT_EQ(lua("return table.concat(filled, ',')"), "12 ana@example.com");
}

TEST_F(InputTest, DefinesActionsOneByOne) {
    lua("input.defineAction({name = 'jump', type = 'button', bindings = {'key:space'}})");
    lua("input.defineAction({name = 'move', type = 'vector', left = {'key:a'}, right = {'key:d'}, bindings = {}})");
    EXPECT_EQ(lua("return table.concat(input.actionNames(), ',')"), "jump,move");
    EXPECT_EQ(lua("local d = input.actionDefinition('move') return d.type .. ' ' .. d.left[1] .. ' ' .. tostring(d.bindings)"), "vector key:a nil");
    EXPECT_EQ(lua("return tostring(input.actionDefinition('fly'))"), "nil");

    lua("input.defineAction({name = 'jump', type = 'button', bindings = {'key:w'}})");
    EXPECT_EQ(lua("return table.concat(input.actionNames(), ',') .. ' ' .. input.actionDefinition('jump').bindings[1]"), "jump,move key:w");

    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::W));
    fixture.frames(1);
    EXPECT_EQ(lua("return input.down('jump')"), "true");

    lua("input.removeAction('jump')");
    EXPECT_EQ(lua("return table.concat(input.actionNames(), ',')"), "move");
    lua("input.clearActions()");
    EXPECT_EQ(lua("return #input.actionNames()"), "0");

    EXPECT_NE(lua("input.defineAction({name = 'x', type = 'button', bindings = {42}})").find("The input binding \"42\" is invalid."), std::string::npos);
    EXPECT_NE(lua("input.defineAction({type = 'button'})").find("An action needs a name and a type."), std::string::npos);
    EXPECT_NE(lua("input.defineAction({name = 'x', type = 'button', bindings = 'key:a'})").find("The \"bindings\" of an action must be a list of bindings."), std::string::npos);
    EXPECT_NE(lua("input.defineAction({name = 'x', type = 'button', hold = true})").find("Unknown key \"hold\" in an action."), std::string::npos);
}

TEST(InputStepTest, CountsEveryPressOnceInFixedSteps) {
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "fixedRate": 30})"}});
    // clang-format off
    fixture.runLua(R"(
        input = require('haylen.input')
        local scene = require('haylen.scene')
        input.loadActions({actions = {{name = 'attack', type = 'button', bindings = {'key:f'}, buffer = 0.1}}})
        attacks, held, consumed = 0, 0, 0
        scene.push({fixedUpdate = function()
            if input.stepPressed('attack') then attacks = attacks + 1 end
            if input.stepDown('attack') then held = held + 1 end
        end})
    )");
    // clang-format on

    // Taps at 120 frames a second reach one step of 30 a second each, and a tap in a slow frame that runs several steps reaches only the first. The first frame enters the scene, which holds input back.
    fixture.frames(1, 0.0);
    haylen::core::Engine& engine = fixture.engine();
    for (int tap = 0; tap < 3; ++tap) {
        engine.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::F});
        engine.handleEvent({.type = haylen::platform::Event::Type::KeyUp, .key = haylen::input::Key::F});
        fixture.frames(5, 1.0 / 120.0);
    }

    EXPECT_EQ(fixture.lua("return attacks .. ' ' .. held"), "3 3");
    engine.handleEvent({.type = haylen::platform::Event::Type::KeyDown, .key = haylen::input::Key::F});
    fixture.frames(1, 1.0 / 10.0);
    EXPECT_EQ(fixture.lua("return attacks .. ' ' .. held"), "4 6");
    EXPECT_EQ(fixture.lua("return input.consumePress('attack') and not input.consumePress('attack')"), "true");
    EXPECT_EQ(fixture.lua("return input.stepReleased('attack')"), "false");
}

TEST_F(InputTest, GivesEachPlayerAnActionMapWithItsOwnDevices) {
    // clang-format off
    lua(R"(
        document = {actions = {{name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}}, {name = 'fire', type = 'button', bindings = {'button:west'}}}}
        input.loadActions(document)
        keyboard = input.newActionMap({mouse = false, gamepad = false, actions = document})
        second = input.newActionMap({keyboard = false, gamepad = 2, actions = document})
    )");
    // clang-format on
    // The engine hides the buttons that are down in its first frame, so the pad presses them after it.
    fixture.frames(1);
    haylen::input::GamepadState pad{.connected = true, .name = "Second Pad"};
    pad.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::South)] = true;
    pad.buttons[static_cast<std::size_t>(haylen::input::GamepadButton::West)] = true;
    fixture.device().setGamepad(1, pad);
    fixture.frames(1);

    EXPECT_EQ(lua("return input.findGamepadPress('south') .. ' ' .. input.findGamepadPress() .. ' ' .. tostring(input.findGamepadPress('north'))"), "2 2 nil");
    EXPECT_EQ(lua("return tostring(second:down('jump')) .. ' ' .. tostring(keyboard:down('jump')) .. ' ' .. tostring(input.down('jump'))"), "true false true");
    EXPECT_EQ(lua("return second.devices.gamepad .. ' ' .. tostring(keyboard.devices.gamepad) .. ' ' .. tostring(input.actions().devices.gamepad)"), "2 false nil");
    EXPECT_EQ(lua("return input.actions() == input.actions() and input.actions() ~= second"), "true");
    fixture.frames(1, 0.0);
    EXPECT_EQ(lua("return second:stepButtons({'fire', 'missing', 'jump'})"), "5");

    // A map of one player defines its actions apart from the actions of the app.
    EXPECT_EQ(lua("return table.concat(second:names(), ',')"), "jump,fire");
    lua("second:define({name = 'taunt', type = 'button', bindings = {'button:north'}})");
    lua("second:define({name = 'jump', type = 'button', bindings = {'button:east'}})");
    EXPECT_EQ(lua("return table.concat(second:names(), ',') .. ' ' .. second:definition('jump').bindings[1] .. ' ' .. second:definition('taunt').bindings[1]"), "jump,fire,taunt button:east button:north");
    EXPECT_EQ(lua("return tostring(second:definition('fly')) .. ' ' .. tostring(input.actionDefinition('taunt')) .. ' ' .. #keyboard:names()"), "nil nil 2");
    lua("second:define({name = 'jump', type = 'button', bindings = {'button:south'}}) second:remove('taunt')");

    EXPECT_EQ(lua("second.devices = {gamepad = 1} second.pressThreshold = 0.25 return second.pressThreshold"), "0.25");
    fixture.frames(1);
    EXPECT_EQ(lua("return second:down('jump')"), "false");
    EXPECT_EQ(lua("input.actions().devices = {gamepad = 2} return input.actions().devices.gamepad"), "2");
    EXPECT_NE(lua("input.newActionMap({gamepads = 2})").find("Unknown option \"gamepads\"."), std::string::npos);
    EXPECT_NE(lua("input.newActionMap({gamepad = 9})").find("The \"gamepad\" of an action map must be an index from 1 to 8, or false for none."), std::string::npos);
    EXPECT_NE(lua("second.devices = {gamepad = 0}").find("The \"gamepad\" of an action map must be an index from 1 to 8, or false for none."), std::string::npos);
    EXPECT_NE(lua("second.pressThreshold = 2").find("The press threshold must be above 0 and at most 1."), std::string::npos);
    EXPECT_NE(lua("return second:stepButtons({1, 2})").find("entry 1 is not one"), std::string::npos);
    EXPECT_NE(lua("return input.gamepadDown('south', 9)").find("gamepad index out of range"), std::string::npos);
    EXPECT_EQ(lua("return input.gamepadConnected(8)"), "false");

    // A map that Lua lets go of leaves the engine at the next frame.
    const std::size_t before = fixture.engine().getService<haylen::input::ActionMaps>().size();
    lua("keyboard = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getService<haylen::input::ActionMaps>().size(), before - 1);
}

// The listeners run once the map read its bindings, so one may change the map, and an action that loses its context or the focus of the window while it is down tells its release.
TEST_F(InputTest, AMapTellsThePressesAndTheReleasesOfItsActions) {
    // clang-format off
    lua(R"(
        heard = {}
        input.loadActions({
            contexts = {{name = 'car'}},
            actions = {
                {name = 'brake', type = 'button', bindings = {'key:space'}, context = 'car'},
                {name = 'steer', type = 'vector', left = {'key:a'}, right = {'key:d'}, up = {'key:w'}, down = {'key:s'}},
                {name = 'leave', type = 'button', bindings = {'key:e'}},
            },
        })
        local function note(kind)
            return function(edge) heard[#heard + 1] = string.format('%s %s %d %d %d', kind, edge.action, edge.value, edge.x, edge.y) end
        end
        input.actions():on('pressed', note('pressed'))
        input.actions():on('released', note('released'))
        input.actions():on('pressed', function(edge)
            if edge.action == 'leave' then
                input.setContext('car', {enabled = false})
                input.removeAction('leave')
            end
        end)
    )");
    // clang-format on
    haylen::core::Engine& engine = fixture.engine();
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::Space));
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::A));
    fixture.frames(2);
    engine.handleEvent(makeKeyEvent(haylen::platform::Event::Type::KeyDown, haylen::input::Key::E));
    fixture.frames(2);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "pressed brake 1 0 0, pressed steer 1 -1 0, pressed leave 1 0 0, released brake 0 0 0");

    lua("heard = {}");
    engine.handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, ', ')"), "released steer 0 0 0");
    EXPECT_NE(lua("input.actions():on('held', print)").find("The action map has no event \"held\". Its events are \"pressed\" and \"released\"."), std::string::npos);
}

// A map that only the plugin keeps comes back as the map itself, and an object of another registered type is refused.
TEST_F(InputTest, AMapOfAScriptComesBackFromThePluginThatKeptIt) {
    lua_register(fixture.lua(), "keepMap", &Binding::native<&keepMap>);
    lua_register(fixture.lua(), "giveMap", &Binding::native<&giveMap>);
    fixture.runLua("handle = keepMap(input.newActionMap()) collectgarbage() map = giveMap(handle) map:define({name = 'jump', type = 'button', bindings = {'key:space'}})");
    EXPECT_EQ(lua("return giveMap(handle):names()[1]"), "jump");
    EXPECT_EQ(lua("return giveMap(0) == input.actions()"), "true");
    EXPECT_NE(lua("return keepMap(require('haylen.graphics').newTexture(4, 4))").find("The object is no action map."), std::string::npos);
}

// The mapping added last that names a gamepad by the USB ids of its maker and product gives it its labels, before the labels that its system reports, until the mapping is removed.
TEST_F(InputTest, MappingsNameTheFaceButtonsOfGamepadsByTheirUsbIds) {
    fixture.device().setGamepad(0, {.connected = true, .name = "Arcade Stick", .labels = haylen::platform::GamepadLabels::Letters, .vendor = 0x2DC8, .product = 0x3106});
    fixture.device().setGamepad(1, {.connected = true, .name = "Other Stick", .vendor = 0x2DC8, .product = 0x0001});
    lua("maker = input.addGamepadMapping({vendor = 0x2DC8, labels = 'swappedLetters'}) product = input.addGamepadMapping({vendor = 0x2DC8, product = 0x3106, labels = 'shapes'})");
    fixture.frames(1);
    EXPECT_EQ(lua("return input.gamepadLabels(1) .. ' ' .. input.gamepadLabels(2)"), "shapes swappedLetters");

    lua("product:disconnect() maker:disconnect()");
    fixture.frames(1);
    EXPECT_EQ(lua("return input.gamepadLabels(1) .. ' ' .. input.gamepadLabels(2)"), "letters unknown");

    // The ids of the gamepad that the person holds name it in a mapping, and a slot without ids gives none.
    EXPECT_EQ(lua("held = input.gamepadIds(1) input.addGamepadMapping({vendor = held.vendor, product = held.product, labels = 'shapes'}) return 'ok'"), "ok");
    fixture.frames(1);
    EXPECT_EQ(lua("return held.vendor .. ' ' .. held.product .. ' ' .. tostring(input.gamepadIds(3))"), "11720 12550 nil");
    EXPECT_EQ(lua("return input.gamepadLabels(1) .. ' ' .. input.gamepadLabels(2)"), "shapes unknown");
    EXPECT_NE(lua("input.addGamepadMapping({vendor = 0, labels = 'shapes'})").find("A gamepad mapping needs the USB vendor id of the maker from 1 to 0xFFFF, not 0."), std::string::npos);
    EXPECT_NE(lua("input.addGamepadMapping({vendor = 1, product = 0x10000, labels = 'shapes'})").find("not 65536."), std::string::npos);
    EXPECT_NE(lua("input.addGamepadMapping({vendor = 1, layout = 'shapes'})").find("Unknown option \"layout\"."), std::string::npos);
}

TEST_F(InputTest, RumblesGamepadsAndNamesTheirFaceButtons) {
    haylen::input::GamepadState pad{.connected = true, .name = "Pad", .labels = haylen::platform::GamepadLabels::Shapes};
    fixture.device().setGamepad(1, pad);
    fixture.device().setGamepad(2, {.connected = true, .name = "Other"});
    fixture.frames(1);
    EXPECT_EQ(lua("return input.gamepadLabels(2) .. ' ' .. input.gamepadLabels(1)"), "shapes unknown");

    EXPECT_EQ(lua("input.rumble(2, {low = 0.6, high = 0.3, duration = 0.5}) input.rumble(3) return 'ok'"), "ok");
    const auto& rumbles = fixture.device().getRumbles();
    ASSERT_EQ(rumbles.size(), 2U);
    EXPECT_EQ(rumbles[0].index, 1U);
    EXPECT_FLOAT_EQ(rumbles[0].low, 0.6F);
    EXPECT_FLOAT_EQ(rumbles[0].high, 0.3F);
    EXPECT_FLOAT_EQ(rumbles[0].duration, 0.5F);
    EXPECT_FLOAT_EQ(rumbles[1].duration, 0.2F);

    // Losing the focus stops every gamepad that rumbled.
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    ASSERT_EQ(rumbles.size(), 4U);
    EXPECT_EQ(rumbles[2].index, 1U);
    EXPECT_EQ(rumbles[2].low + rumbles[2].high, 0.0F);
    EXPECT_EQ(rumbles[3].index, 2U);

    EXPECT_NE(lua("input.rumble(1, {low = 2})").find("The motors of a rumble run from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("input.rumble(1, {duration = 0})").find("A rumble lasts a positive number of seconds."), std::string::npos);
    EXPECT_NE(lua("input.rumble(1, {strong = 1})").find("Unknown option \"strong\"."), std::string::npos);
    EXPECT_NE(lua("input.rumble(9)").find("gamepad index out of range"), std::string::npos);
}

// The input that the app emits reaches it at the start of the next frame as the input of the player, with its places in design units and the modifiers that the keys before it in the list hold.
TEST_F(InputTest, HandsTheInputThatTheAppEmitsToTheNextFrame) {
    fixture.device().resize({960.0F, 540.0F});
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        input.on('keyDown', function(e) heard[#heard + 1] = e.key .. ' ' .. tostring(e.modifiers.shift) end)
        input.on('mouseDown', function(e) heard[#heard + 1] = e.button .. ' ' .. e.x .. ',' .. e.y end)
        input.on('character', function(e) heard[#heard + 1] = e.character end)
        input.on('touchBegan', function(e) heard[#heard + 1] = e.touches[1].id .. ' ' .. e.touches[1].x .. ',' .. e.touches[1].y end)
        input.emit({
            {type = 'keyDown', key = 'leftShift'},
            {type = 'keyDown', key = 'a'},
            {type = 'mouseMove', x = 200, y = 100},
            {type = 'mouseDown', button = 'right'},
            {type = 'character', character = 'é'},
            {type = 'touchBegan', touches = {{id = 3, x = 40, y = 60}}},
        })
    )");
    // clang-format on
    EXPECT_EQ(lua("return #heard .. ' ' .. tostring(input.keyDown('a'))"), "0 false");

    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(heard, '|')"), "leftShift false|a true|right 200.0,100.0|é|3 40.0,60.0");
    EXPECT_EQ(lua("local x, y = input.mousePosition() return tostring(input.keyDown('a')) .. ' ' .. tostring(input.mouseDown('right')) .. ' ' .. x .. ',' .. y"), "true true 200.0,100.0");
}

// The turns of a crown or a bezel add up within a frame, reach the listeners of `rotary` and end with the frame.
TEST_F(InputTest, ReadsTheTurnsOfTheRotaryInput) {
    fixture.runLua("turns = {} input.on('rotary', function(e) turns[#turns + 1] = e.rotation end)");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Rotary, .rotation = 0.5F});
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Rotary, .rotation = 0.25F});
    EXPECT_EQ(lua("return input.rotary()"), "0.75");

    fixture.frames(1);
    EXPECT_EQ(lua("return table.concat(turns, '|') .. ' ' .. input.rotary()"), "0.5|0.25 0.0");

    fixture.runLua("input.emit({{type = 'rotary', rotation = -1}})");
    fixture.frames(1);
    EXPECT_EQ(lua("return turns[3]"), "-1.0");
    EXPECT_NE(lua("input.emit({{type = 'rotary', rotation = 1 / 0}})").find("are finite numbers."), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'rotary', x = 1}})").find("The input \"rotary\" takes no field \"x\"."), std::string::npos);
}

// A list with a mistake posts none of its inputs, and the error names the mistake.
TEST_F(InputTest, RefusesTheInputThatTheAppEmitsWithAMistake) {
    fixture.runLua("heard = 0 input.on('keyDown', function() heard = heard + 1 end)");
    EXPECT_NE(lua("input.emit({{type = 'keyDown', key = 'a'}, {type = 'keyDown'}})").find("The input \"keyDown\" names its \"key\", such as \"space\"."), std::string::npos);
    fixture.frames(1);
    EXPECT_EQ(lua("return heard"), "0");

    EXPECT_NE(lua("input.emit({{type = 'focusLost'}})").find("An app posts the inputs \"keyDown\""), std::string::npos);
    EXPECT_NE(lua("input.emit({'keyDown'})").find("The input 1 of \"input.emit\" is no table."), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'keyDown', key = 'a', x = 1}})").find("The input \"keyDown\" takes no field \"x\"."), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'keyDown', key = 'a', strength = 1}})").find("Unknown option \"strength\"."), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'mouseMove', x = 1}})").find("names \"x\" and \"y\" together"), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'mouseMove', x = 0 / 0, y = 1}})").find("are finite numbers."), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'character', character = 'ab'}})").find("a text of one character"), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'touchBegan', touches = {}}})").find("An input of fingers holds from 1 to 10 fingers."), std::string::npos);
    EXPECT_NE(lua("input.emit({{type = 'touchBegan'}})").find("The input \"touchBegan\" names its \"touches\""), std::string::npos);
}

// A virtual gamepad that the app adds is a gamepad from the next frame on, next to the gamepads of the platform, with the whole state that the app writes, and hears the rumbles that the app sends it.
TEST_F(InputTest, ReadsAVirtualGamepadThatTheAppWrites) {
    fixture.device().setGamepad(0, {.connected = true, .name = "Pad"});
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        rumbles = {}
        pad = input.addGamepad({name = 'Remote', labels = 'shapes', onRumble = function(rumble)
            rumbles[#rumbles + 1] = rumble.low .. ' ' .. rumble.high .. ' ' .. rumble.duration
        end})
        pad:write({buttons = {south = true}, axes = {leftX = -1}})
    )");
    // clang-format on
    EXPECT_EQ(lua("return tostring(pad.index)"), "nil");

    fixture.frames(1);
    EXPECT_EQ(lua("return pad.index .. ' ' .. input.gamepadName(2) .. ' ' .. input.gamepadLabels(2)"), "2 Remote shapes");
    EXPECT_EQ(lua("return tostring(input.gamepadDown('south', 2)) .. ' ' .. input.gamepadAxis('leftX', 2)"), "true -1.0");

    lua("pad:write({buttons = {east = true}})");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.gamepadDown('south', 2)) .. ' ' .. tostring(input.gamepadDown('east', 2)) .. ' ' .. input.gamepadAxis('leftX', 2)"), "false true 0.0");

    lua("input.rumble(2, {low = 0.5, high = 0.25, duration = 1})");
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::FocusLost});
    EXPECT_EQ(lua("return table.concat(rumbles, '|')"), "0.5 0.25 1.0|0.0 0.0 0.0");
    EXPECT_TRUE(fixture.device().getRumbles().empty());

    EXPECT_NE(lua("pad:write({buttons = {jump = true}})").find("A gamepad has no button \"jump\"."), std::string::npos);
    EXPECT_NE(lua("pad:write({axes = {leftX = 2}})").find("The axis \"leftX\" of a virtual gamepad runs from -1 to 1."), std::string::npos);
    EXPECT_NE(lua("pad:write({axes = {leftTrigger = -1}})").find("The axis \"leftTrigger\" of a virtual gamepad runs from 0 to 1."), std::string::npos);
    EXPECT_NE(lua("input.addGamepad({labels = 'runes'})").find("unknown value 'runes'"), std::string::npos);

    lua("pad:remove()");
    EXPECT_NE(lua("return pad.index").find("The virtual gamepad was removed or its owner ended."), std::string::npos);
    EXPECT_NE(lua("pad:write({})").find("The virtual gamepad was removed or its owner ended, so it takes no state."), std::string::npos);
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.gamepadConnected(2)) .. ' ' .. tostring(input.gamepadConnected(1))"), "false true");
}

// A virtual gamepad leaves with its owner.
TEST_F(InputTest, RemovesAVirtualGamepadWithItsOwner) {
    fixture.runLua("holder = {} pad = input.addGamepad({owner = holder})");
    fixture.frames(1);
    EXPECT_EQ(lua("return pad.index .. ' ' .. input.gamepadName(1)"), "1 Virtual Gamepad");

    fixture.runLua("holder = nil collectgarbage()");
    fixture.frames(2);
    EXPECT_EQ(lua("return tostring(input.gamepadConnected(1))"), "false");
    EXPECT_NE(lua("return pad.index").find("The virtual gamepad was removed or its owner ended."), std::string::npos);
}

// A device that a plugin adds reaches Lua by the paths of its controls from the next frame on, with as many numbers as each kind of control uses, and the app runs its motors through its plugin.
TEST_F(InputTest, ReadsAndRumblesTheDevicesOfPlugins) {
    const haylen::input::DevicesClient devices(fixture.engine().findObject(haylen::core::Names::intern(haylen::input::DevicesClient::kName)));
    const std::array<HaylenInputDevicesControl, 2> controls{haylen::input::DevicesClient::Control::toC({.name = "brake", .kind = haylen::input::ControlKind::Axis}), haylen::input::DevicesClient::Control::toC({.name = "tilt", .kind = haylen::input::ControlKind::Vector3})};
    Pedals pedals;
    const HaylenHandle id = devices.add(pedals.getClient(), {.layout = "pedals", .name = "Test Pedals", .controls = controls}, test::Owners::make(fixture.engine()));
    const std::array<HaylenInputDevicesValue, 2> values{haylen::input::DevicesClient::Value::toC({.control = 0, .value = {0.75F, 0.0F, 0.0F, 0.0F}}), haylen::input::DevicesClient::Value::toC({.control = 1, .value = {0.5F, -1.0F, 0.25F, 0.0F}})};
    devices.write(id, values);
    EXPECT_EQ(lua("return input.control('<pedals>/brake')"), "nil");

    fixture.frames(1);
    const std::string device = "input.devices()[1]";
    EXPECT_EQ(lua("return " + device + ".id == " + std::to_string(id) + " and " + device + ".layout .. ' ' .. " + device + ".name .. ' ' .. " + device + ".controls[2].name .. ' ' .. " + device + ".controls[2].kind"), "pedals Test Pedals tilt vector3");
    EXPECT_EQ(lua("return input.control('<pedals>/brake')"), "0.75");
    EXPECT_EQ(lua("local x, y, z = input.control('<pedals>/tilt') return x .. ' ' .. y .. ' ' .. z"), "0.5 -1.0 0.25");
    EXPECT_EQ(lua("return input.controlPressed('<pedals>/brake') and input.controlDown('<pedals>/brake') and not input.controlReleased('<pedals>/brake')"), "true");
    EXPECT_NE(lua("return input.control('pedals')").find("names no control"), std::string::npos);

    EXPECT_EQ(lua("input.rumbleDevice(" + std::to_string(id) + ", {low = 0.5, high = 0.25, duration = 1}) return 'ok'"), "ok");
    EXPECT_EQ(pedals.rumbles, std::vector<float>{0.5F});
    EXPECT_NE(lua("input.rumbleDevice(" + std::to_string(id) + ", {low = 2})").find("The motors of a rumble run from 0 to 1."), std::string::npos);

    devices.remove(id);
    EXPECT_NE(lua("input.rumbleDevice(" + std::to_string(id) + ")").find("was removed or its owner ended"), std::string::npos);
}

// A source of an action stands in for the bindings of the action to the controls of its layouts until it is removed or its owner ends.
TEST_F(InputTest, ReadsTheSourcesOfActionsInPlaceOfTheirBindings) {
    const haylen::input::DevicesClient devices(fixture.engine().findObject(haylen::core::Names::intern(haylen::input::DevicesClient::kName)));
    const std::array<HaylenInputDevicesControl, 1> controls{haylen::input::DevicesClient::Control::toC({.name = "brake", .kind = haylen::input::ControlKind::Axis})};
    Pedals pedals;
    const HaylenHandle id = devices.add(pedals.getClient(), {.layout = "pedals", .name = "Test Pedals", .controls = controls}, test::Owners::make(fixture.engine()));
    const std::array<HaylenInputDevicesValue, 1> values{haylen::input::DevicesClient::Value::toC({.control = 0, .value = {1.0F, 0.0F, 0.0F, 0.0F}})};
    devices.write(id, values);
    lua("input.loadActions({actions = {{name = 'stop', type = 'button', bindings = {'<pedals>/brake'}}}}) holder = {} source = input.addActionSource('stop', {'pedals'}, {owner = holder})");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.down('stop')) .. ' ' .. source.action .. ' ' .. source.layouts[1] .. ' ' .. tostring(source.removed)"), "false stop pedals false");

    lua("source:update(1)");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.down('stop'))"), "true");

    lua("source:update(0) holder = nil collectgarbage()");
    fixture.frames(2);
    EXPECT_EQ(lua("return tostring(input.down('stop')) .. ' ' .. tostring(source.removed)"), "true true");

    lua("removed = input.addActionSource('stop', {'pedals'}) removed:remove()");
    fixture.frames(1);
    EXPECT_EQ(lua("return tostring(input.down('stop')) .. ' ' .. tostring(removed.removed)"), "true true");
    EXPECT_NE(lua("input.addActionSource('stop', {1})").find("entry 1 is not one"), std::string::npos);
    devices.remove(id);
}

TEST(InputBindingTest, ReportsThePointerCapture) {
    test::LuaFixture fixture;
    fixture.runLua("input = require('haylen.input')");
    EXPECT_EQ(fixture.lua("return input.pointerCaptured()"), "false");
    fixture.engine().getService<haylen::input::Input>().setPointerCaptured(true);
    EXPECT_EQ(fixture.lua("return input.pointerCaptured()"), "true");
}

TEST(InputBindingTest, RejectsDeadZonesAndThresholdsOutOfRange) {
    test::LuaFixture fixture;
    fixture.runLua("input = require('haylen.input')");
    EXPECT_NE(fixture.lua("input.setGamepadDeadZone(1)").find("The gamepad dead zone must be at least 0 and below 1."), std::string::npos);
    EXPECT_NE(fixture.lua("input.setGamepadDeadZone(-0.5)").find("The gamepad dead zone must be at least 0 and below 1."), std::string::npos);
    EXPECT_NE(fixture.lua("input.setPressThreshold(0)").find("The press threshold must be above 0 and at most 1."), std::string::npos);
    EXPECT_NE(fixture.lua("input.setPressThreshold(2)").find("The press threshold must be above 0 and at most 1."), std::string::npos);
    EXPECT_EQ(fixture.lua("input.setGamepadDeadZone(0) input.setPressThreshold(1) return input.gamepadDeadZone()"), "0.0");
}

} // namespace haylen::lua::input
