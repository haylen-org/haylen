#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionEvent.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/ActionSources.hpp"
#include "haylen/input/ControlKind.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/DeviceState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Triggers.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/platform/Event.hpp"
#include "input/InputFixture.hpp"
#include "support/ActionBindings.hpp"

namespace haylen::input {

class ActionMapTest : public InputFixture {};

TEST_F(ActionMapTest, LoadsSavesAndReportsActions) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "actions": [
            {"name": "attack", "type": "button", "bindings": ["key:space", "mouse:left", "button:south", "virtual:attack"]},
            {"name": "zoom", "type": "axis", "positive": ["key:e", "axis:rightTrigger+"], "negative": ["key:q"]},
            {"name": "move", "type": "vector", "up": ["key:w"], "down": ["key:s"], "left": ["key:a"], "right": ["key:d"], "bindings": ["stick:left", "virtualStick:move"]}
        ]
    })");
    // clang-format on

    ActionMap actions;
    actions.load(document);
    EXPECT_EQ(actions.getNames(), (std::vector<std::string>{"attack", "zoom", "move"}));
    EXPECT_EQ(actions.save(), document);
    ASSERT_NE(actions.findAction("move"), nullptr);
    EXPECT_EQ(actions.findAction("move")->type, ActionMap::Action::Type::Vector);
    EXPECT_EQ(actions.findAction("missing"), nullptr);

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::D), viewport);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::W), viewport);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::E), viewport);
    input.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, MouseButton::Left), viewport);
    actions.update(input, virtualInput, false);

    EXPECT_TRUE(actions.isPressed("attack"));
    EXPECT_TRUE(actions.isDown("attack"));
    EXPECT_FLOAT_EQ(actions.getValue("zoom"), 1.0F);
    EXPECT_NEAR(actions.getVector("move").getLength(), 1.0F, 1e-5F);
    EXPECT_GT(actions.getVector("move").x, 0.0F);
    EXPECT_LT(actions.getVector("move").y, 0.0F);

    input.endFrame();
    input.handleEvent(makeMouseEvent(platform::Event::Type::MouseUp, MouseButton::Left), viewport);
    actions.update(input, virtualInput, false);
    EXPECT_FALSE(actions.isPressed("attack"));
    EXPECT_TRUE(actions.isReleased("attack"));

    EXPECT_FALSE(actions.isDown("missing"));
    EXPECT_FALSE(actions.isPressed("missing"));
    EXPECT_FALSE(actions.isReleased("missing"));
    EXPECT_EQ(actions.getValue("missing"), 0.0F);
    EXPECT_EQ(actions.getVector("missing"), math::Vec2{});
}

TEST_F(ActionMapTest, VirtualControlsAndGamepadsDriveActions) {
    ActionMap actions;
    actions.define({.name = "attack", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("virtual:attack"), test::ActionBindings::parse("button:east")}});
    actions.define({.name = "move", .type = ActionMap::Action::Type::Vector, .bindings = {test::ActionBindings::parse("virtualStick:move"), test::ActionBindings::parse("stick:left")}});
    actions.define({.name = "aim", .type = ActionMap::Action::Type::Axis, .positive = {test::ActionBindings::parse("axis:leftX+")}});

    Input input;
    VirtualInput virtualInput;
    virtualInput.setButton("attack", true);
    virtualInput.setStick("move", math::Vec2(0.0F, -1.0F));
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isDown("attack"));
    EXPECT_EQ(actions.getVector("move"), math::Vec2(0.0F, -1.0F));

    virtualInput.clear();
    std::array<GamepadState, 2> states{GamepadState{}, makeGamepad(GamepadButton::East, 1.0F)};
    states[0].connected = true;
    input.updateGamepads(states);
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isDown("attack"));
    EXPECT_NEAR(actions.getVector("move").x, 1.0F, 1e-5F);
    EXPECT_NEAR(actions.getValue("aim"), 1.0F, 1e-5F);

    actions.setDevices({.gamepads = ActionMap::Devices::Gamepads::One, .gamepad = 0});
    actions.update(input, virtualInput, false);
    EXPECT_FALSE(actions.isDown("attack"));
    EXPECT_EQ(actions.getVector("move"), math::Vec2{});
    EXPECT_EQ(actions.getValue("aim"), 0.0F);

    actions.setDevices({});
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isDown("attack"));

    actions.define({.name = "attack", .type = ActionMap::Action::Type::Button});
    const ActionMap::Action* attack = actions.findAction("attack");
    ASSERT_NE(attack, nullptr);
    EXPECT_TRUE(attack->bindings.empty());
    EXPECT_EQ(actions.getNames().front(), "attack");
    actions.remove("attack");
    EXPECT_EQ(actions.findAction("attack"), nullptr);
    actions.clear();
    EXPECT_TRUE(actions.getNames().empty());
}

// Bindings read the controls of the devices of plugins by their paths, and their modifiers shape what they read and save with them.
TEST_F(ActionMapTest, ReadsTheControlsOfPluginsAndShapesBindingsWithModifiers) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "actions": [
            {"name": "horn", "type": "button", "bindings": ["<wheel>/horn"]},
            {"name": "steer", "type": "axis", "positive": [{"binding": "<wheel>/steer+", "deadZone": 0.2}], "negative": ["<wheel>/steer-"]},
            {"name": "look", "type": "vector", "bindings": [{"binding": "<wheel>/shifter", "scale": 0.5, "invertY": true}]}
        ]
    })");
    // clang-format on
    ActionMap actions;
    actions.load(document);
    EXPECT_EQ(actions.save(), document);

    Input input;
    VirtualInput virtualInput;
    DeviceState wheel{.id = 1, .layout = "wheel", .name = "Test Wheel"};
    wheel.controls = {{.name = "steer", .kind = ControlKind::Axis}, {.name = "horn", .kind = ControlKind::Button}, {.name = "shifter", .kind = ControlKind::Vector2}};
    input.addDevice(std::move(wheel));
    const std::array<math::Vec4, 3> values{math::Vec4{0.6F, 0.0F, 0.0F, 0.0F}, math::Vec4{1.0F, 0.0F, 0.0F, 0.0F}, math::Vec4{0.0F, 1.0F, 0.0F, 0.0F}};
    input.updateDevice(1, values);
    actions.update(input, virtualInput, false);

    EXPECT_TRUE(actions.isPressed("horn"));
    EXPECT_NEAR(actions.getValue("steer"), 0.5F, 1e-5F);
    EXPECT_NEAR(actions.getVector("look").y, -0.5F, 1e-5F);

    const std::array<math::Vec4, 3> left{math::Vec4{-0.15F, 0.0F, 0.0F, 0.0F}, math::Vec4{}, math::Vec4{}};
    input.updateDevice(1, left);
    actions.update(input, virtualInput, false);
    EXPECT_NEAR(actions.getValue("steer"), -0.15F, 1e-5F);
    EXPECT_TRUE(actions.isReleased("horn"));

    // clang-format off
    const std::array<std::string_view, 8> invalid{
        R"({"actions": [{"name": "a", "type": "button", "bindings": ["<Wheel>/horn"]}]})",
        R"({"actions": [{"name": "a", "type": "button", "bindings": [{"binding": "key:a", "invertY": true}]}]})",
        R"({"actions": [{"name": "a", "type": "button", "bindings": [{"binding": "key:a", "deadZone": 1}]}]})",
        R"({"actions": [{"name": "a", "type": "button", "bindings": [{"binding": "key:a", "ease": 2}]}]})",
        R"({"actions": [{"name": "a", "type": "button", "bindings": [{"binding": "key:a", "angularDeadZone": 0.2}]}]})",
        R"({"actions": [{"name": "a", "type": "vector", "bindings": [{"binding": "stick:left", "angularDeadZone": 0.8}]}]})",
        R"({"actions": [{"name": "a", "type": "vector", "bindings": [{"binding": "stick:left", "deadZone": 0.5, "outerDeadZone": 0.5}]}]})",
        R"({"actions": [{"name": "a", "type": "vector", "bindings": ["<wheel>/steer+"]}]})",
    };
    // clang-format on
    for (const std::string_view text : invalid) {
        EXPECT_THROW(actions.load(core::Json::parse(text)), std::invalid_argument) << text;
    }
}

// A push close to an axis runs along it, the directions between two axes stretch without a jump, and the outer dead zone and the curve shape how far a push reaches.
TEST_F(ActionMapTest, ShapesTheDirectionAndTheReachOfAStick) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "actions": [
            {"name": "walk", "type": "vector", "bindings": [{"binding": "virtualStick:walk", "angularDeadZone": 0.25}]},
            {"name": "look", "type": "vector", "bindings": [{"binding": "virtualStick:look", "deadZone": 0.1, "outerDeadZone": 0.1, "curve": 2}]}
        ]
    })");
    // clang-format on
    ActionMap actions;
    actions.load(document);
    EXPECT_EQ(actions.save(), document);

    Input input;
    VirtualInput virtualInput;
    // clang-format off
    const auto walk = [&](float angle, float length) {
        virtualInput.setStick("walk", {std::sin(angle) * length, -std::cos(angle) * length});
        actions.update(input, virtualInput, false);
        return actions.getVector("walk");
    };
    // clang-format on

    EXPECT_EQ(walk(0.2F, 1.0F).x, 0.0F);
    EXPECT_NEAR(walk(0.2F, 0.6F).y, -0.6F, 1e-5F);
    EXPECT_EQ(walk(-0.2F, 1.0F).x, 0.0F);
    EXPECT_EQ(walk(math::Math::kHalfPi - 0.2F, 1.0F).y, 0.0F);
    EXPECT_EQ(walk(math::Math::kPi + 0.2F, 1.0F).x, 0.0F);

    EXPECT_NEAR(walk(0.2501F, 1.0F).x, 0.0F, 1e-3F);
    const math::Vec2 between = walk(-0.5F, 0.8F);
    EXPECT_NEAR(between.getLength(), 0.8F, 1e-5F);
    EXPECT_NEAR(std::atan2(between.x, -between.y), -0.25F / (math::Math::kPi * 0.25F - 0.25F) * math::Math::kPi * 0.25F, 1e-4F);
    const math::Vec2 diagonal = walk(math::Math::kPi * 0.25F, 1.0F);
    EXPECT_NEAR(diagonal.x, -diagonal.y, 1e-5F);

    // clang-format off
    const auto look = [&](float push) {
        virtualInput.setStick("look", {push, 0.0F});
        actions.update(input, virtualInput, false);
        return actions.getVector("look").x;
    };
    // clang-format on
    EXPECT_EQ(look(0.1F), 0.0F);
    EXPECT_NEAR(look(0.5F), 0.25F, 1e-5F);
    EXPECT_NEAR(look(0.92F), 1.0F, 1e-5F);
}

// A source of an action stands in for its bindings to the controls of its layouts and leaves its other bindings alone, until its owner ends.
TEST_F(ActionMapTest, ReadsASourceOfAnActionInPlaceOfItsBindingsToTheLayoutsOfTheSource) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "actions": [
            {"name": "horn", "type": "button", "bindings": ["<wheel>/horn", "key:h"]},
            {"name": "steer", "type": "axis", "positive": ["<wheel>/steer+"], "negative": ["<wheel>/steer-"]},
            {"name": "look", "type": "vector", "bindings": ["<wheel>/shifter"]}
        ]
    })");
    // clang-format on
    ActionMap actions;
    actions.load(document);
    Input input;
    VirtualInput virtualInput;
    DeviceState wheel{.id = 1, .layout = "wheel", .name = "Test Wheel"};
    wheel.controls = {{.name = "steer", .kind = ControlKind::Axis}, {.name = "horn", .kind = ControlKind::Button}, {.name = "shifter", .kind = ControlKind::Vector2}};
    input.addDevice(std::move(wheel));
    const std::array<math::Vec4, 3> values{math::Vec4{0.6F, 0.0F, 0.0F, 0.0F}, math::Vec4{1.0F, 0.0F, 0.0F, 0.0F}, math::Vec4{0.0F, 1.0F, 0.0F, 0.0F}};
    input.updateDevice(1, values);

    core::LifetimeSource owner;
    ActionSources& sources = input.getActionSources();
    const std::uint64_t horn = sources.add("horn", {"wheel"}, owner.getLifetime());
    const std::uint64_t steer = sources.add("steer", {"wheel"}, owner.getLifetime());
    const std::uint64_t look = sources.add("look", {"pedals", "wheel"}, owner.getLifetime());
    actions.update(input, virtualInput, false);
    EXPECT_FALSE(actions.isDown("horn"));
    EXPECT_EQ(actions.getValue("steer"), 0.0F);
    EXPECT_EQ(actions.getVector("look").y, 0.0F);

    sources.update(horn, 1.0F, {});
    sources.update(steer, -0.4F, {});
    sources.update(look, 0.0F, {0.5F, 0.0F});
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isPressed("horn"));
    EXPECT_NEAR(actions.getValue("steer"), -0.4F, 1e-5F);
    EXPECT_NEAR(actions.getVector("look").x, 0.5F, 1e-5F);

    // The key of the horn still reads while its source rests.
    sources.update(horn, 0.0F, {});
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::H), makeIdentityViewport());
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isDown("horn"));

    owner.end();
    EXPECT_EQ(sources.find("steer"), nullptr);
    actions.update(input, virtualInput, false);
    EXPECT_NEAR(actions.getValue("steer"), 0.6F, 1e-5F);
    EXPECT_NEAR(actions.getVector("look").y, 1.0F, 1e-5F);
    EXPECT_THROW(static_cast<void>(sources.add("", {"wheel"}, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(sources.add("horn", {}, {})), std::invalid_argument);
}

TEST_F(ActionMapTest, PressThresholdDecidesWhenAnActionIsDown) {
    ActionMap actions;
    actions.define({.name = "aim", .type = ActionMap::Action::Type::Axis, .positive = {test::ActionBindings::parse("axis:leftX+")}});
    Input input;
    VirtualInput virtualInput;
    std::array<GamepadState, 1> states{makeGamepad(GamepadButton::South, 0.7F)};
    input.updateGamepads(states);
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isDown("aim"));

    actions.setPressThreshold(0.75F);
    actions.update(input, virtualInput, false);
    EXPECT_FALSE(actions.isDown("aim"));

    // A threshold of 0 or less would hold every action down forever, and one above 1 would never press any.
    EXPECT_THROW(actions.setPressThreshold(0.0F), std::invalid_argument);
    EXPECT_THROW(actions.setPressThreshold(1.5F), std::invalid_argument);
    actions.setPressThreshold(1.0F);
    states[0] = makeGamepad(GamepadButton::South, 1.0F);
    input.updateGamepads(states);
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isPressed("aim"));
}

// The crown or the bezel of a watch turns an axis by the steps of the frame in each way, up to one, and the turn ends with the frame.
TEST_F(ActionMapTest, TheRotaryInputTurnsAnAxisByTheStepsOfTheFrame) {
    ActionMap actions;
    actions.define({.name = "zoom", .type = ActionMap::Action::Type::Axis, .positive = {test::ActionBindings::parse("rotary:clockwise")}, .negative = {test::ActionBindings::parse("rotary:counterClockwise")}});
    EXPECT_EQ(test::ActionBindings::parse("rotary:counterClockwise").toString(), "rotary:counterClockwise");
    EXPECT_FALSE(ActionMap::Binding::parse("rotary:left").has_value());

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    input.handleEvent({.type = platform::Event::Type::Rotary, .rotation = 0.25F}, viewport);
    input.handleEvent({.type = platform::Event::Type::Rotary, .rotation = 0.25F}, viewport);
    actions.update(input, virtualInput, false);
    EXPECT_NEAR(input.getRotary(), 0.5F, 1e-5F);
    EXPECT_NEAR(actions.getValue("zoom"), 0.5F, 1e-5F);

    input.endFrame();
    input.handleEvent({.type = platform::Event::Type::Rotary, .rotation = -3.0F}, viewport);
    actions.update(input, virtualInput, false);
    EXPECT_NEAR(actions.getValue("zoom"), -1.0F, 1e-5F);

    input.endFrame();
    actions.update(input, virtualInput, false);
    EXPECT_EQ(input.getRotary(), 0.0F);
    EXPECT_EQ(actions.getValue("zoom"), 0.0F);
}

TEST_F(ActionMapTest, BlockedInputHoldsEveryControlUntilItIsReleased) {
    ActionMap actions;
    actions.define({.name = "key", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("key:p")}});
    actions.define({.name = "mouse", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("mouse:right")}});
    actions.define({.name = "button", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("button:start")}});
    actions.define({.name = "axis", .type = ActionMap::Action::Type::Axis, .positive = {test::ActionBindings::parse("axis:leftX+")}});
    actions.define({.name = "virtual", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("virtual:attack")}});
    actions.define({.name = "stick", .type = ActionMap::Action::Type::Vector, .bindings = {test::ActionBindings::parse("virtualStick:move")}});
    const std::array<std::string, 6> names{"key", "mouse", "button", "axis", "virtual", "stick"};
    // clang-format off
    const auto read = [&actions, &names](bool (ActionMap::*query)(std::string_view) const noexcept) {
        std::string result;
        for (const std::string& name : names) {
            result += (actions.*query)(name) ? '1' : '0';
        }

        return result;
    };
    // clang-format on

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    std::array<GamepadState, 1> gamepads{makeGamepad(GamepadButton::Start, 1.0F)};
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::P), viewport);
    actions.update(input, virtualInput, false);
    EXPECT_EQ(read(&ActionMap::isPressed), "100000");

    // Blocked input reads as idle, so the held key releases, and controls pressed meanwhile stay up.
    input.endFrame();
    input.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, MouseButton::Right), viewport);
    input.updateGamepads(gamepads);
    virtualInput.setButton("attack", true);
    virtualInput.setStick("move", math::Vec2(1.0F, 0.0F));
    actions.update(input, virtualInput, true);
    EXPECT_TRUE(actions.isReleased("key"));
    EXPECT_EQ(read(&ActionMap::isDown), "000000");
    EXPECT_EQ(actions.getValue("axis"), 0.0F);

    // Controls still held when input returns read as up until they are released, instead of pressing again.
    input.endFrame();
    actions.update(input, virtualInput, false);
    EXPECT_EQ(read(&ActionMap::isDown), "000000");
    EXPECT_EQ(actions.getVector("stick"), math::Vec2{});

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::P), viewport);
    input.handleEvent(makeMouseEvent(platform::Event::Type::MouseUp, MouseButton::Right), viewport);
    gamepads[0] = GamepadState{.connected = true};
    input.updateGamepads(gamepads);
    virtualInput.clear();
    actions.update(input, virtualInput, false);
    EXPECT_EQ(read(&ActionMap::isDown), "000000");

    input.endFrame();
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::P), viewport);
    input.handleEvent(makeMouseEvent(platform::Event::Type::MouseDown, MouseButton::Right), viewport);
    gamepads[0] = makeGamepad(GamepadButton::Start, 1.0F);
    input.updateGamepads(gamepads);
    virtualInput.setButton("attack", true);
    virtualInput.setStick("move", math::Vec2(1.0F, 0.0F));
    actions.update(input, virtualInput, false);
    EXPECT_EQ(read(&ActionMap::isPressed), "111111");
    EXPECT_EQ(actions.getVector("stick"), math::Vec2(1.0F, 0.0F));
}

TEST_F(ActionMapTest, GivesAKeyPressedAgainWithinAFrameToTheSideThatHoldsItNow) {
    ActionMap actions;
    actions.define({.name = "back", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("key:escape")}});
    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    ActionMap::Capture capture;
    capture.keys.set(static_cast<std::size_t>(Key::Escape));
    actions.setCapture(capture);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Escape), viewport);
    actions.update(input, virtualInput, false);
    EXPECT_FALSE(actions.isDown("back"));

    // The UI lets go, and the key goes up and down again within one frame.
    actions.setCapture({});
    input.endFrame();
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::Escape), viewport);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Escape), viewport);
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isPressed("back"));
}

TEST_F(ActionMapTest, PressesAnActionAgainOnceItsButtonWasLetGoAndPressedWithinAFrame) {
    constexpr auto kSouth = static_cast<std::size_t>(GamepadButton::South);
    ActionMap actions;
    // clang-format off
    actions.load(core::Json::parse(R"({"actions": [
        {"name": "jump", "type": "button", "bindings": ["key:enter", "button:south"]},
        {"name": "jab", "type": "button", "bindings": ["button:south"], "trigger": {"type": "tap", "seconds": 0.2}}
    ]})"));
    // clang-format on
    std::vector<std::string> heard;
    const core::LifetimeSource owner;
    const core::Connection presses = actions.on(ActionEvent::Pressed, [&heard](const ActionMap::Edge& edge) { heard.push_back(edge.action + " pressed"); }, owner.getLifetime());
    const core::Connection releases = actions.on(ActionEvent::Released, [&heard](const ActionMap::Edge& edge) { heard.push_back(edge.action + " released"); }, owner.getLifetime());

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    std::array<GamepadState, 1> pads{GamepadState{.connected = true}};
    // clang-format off
    const auto frame = [&](bool down, std::uint32_t count) {
        pads[0].buttons[kSouth] = down;
        pads[0].presses[kSouth] = count;
        input.updateGamepads(pads);
        input.advance(0.1F);
        actions.update(input, virtualInput, false);
        EXPECT_TRUE(actions.notify().empty());
        input.endFrame();
        actions.beginStep(0.1F);
        return std::exchange(heard, {});
    };
    // clang-format on

    // A tap that began and ended between two frames of a connected gamepad lasts one frame.
    EXPECT_TRUE(frame(false, 0).empty());
    EXPECT_EQ(frame(false, 1), (std::vector<std::string>{"jump pressed"}));
    EXPECT_TRUE(actions.isStepPressed("jump"));
    EXPECT_EQ(frame(false, 1), (std::vector<std::string>{"jump released", "jab pressed"}));
    EXPECT_TRUE(actions.isStepReleased("jump"));
    EXPECT_EQ(frame(false, 1), (std::vector<std::string>{"jab released"}));

    EXPECT_EQ(frame(true, 2), (std::vector<std::string>{"jump pressed"}));
    EXPECT_EQ(frame(true, 3), (std::vector<std::string>{"jump released", "jump pressed", "jab pressed"}));
    EXPECT_TRUE(actions.isDown("jump"));
    EXPECT_TRUE(actions.isStepReleased("jump"));
    EXPECT_TRUE(actions.isStepPressed("jump"));
    EXPECT_EQ(frame(true, 4), (std::vector<std::string>{"jump released", "jump pressed", "jab released", "jab pressed"}));

    // The key holds the action on its own, so the button presses nothing, as with a remote that reports one press as both.
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Enter), viewport);
    EXPECT_EQ(frame(true, 4), (std::vector<std::string>{"jab released"}));
    EXPECT_EQ(frame(true, 5), (std::vector<std::string>{"jab pressed"}));
}

TEST_F(ActionMapTest, PressesAnActionAgainInTheFrameAfterATap) {
    ActionMap actions;
    for (const std::string binding : {"key:enter", "mouse:left", "button:south", "virtual:jump"}) {
        actions.define({.name = binding, .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse(binding)}});
    }

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    std::array<GamepadState, 1> pads{GamepadState{.connected = true}};
    bool held = false;
    // clang-format off
    const auto change = [&](bool down) {
        held = down;
        input.handleEvent(makeKeyEvent(down ? platform::Event::Type::KeyDown : platform::Event::Type::KeyUp, Key::Enter), viewport);
        input.handleEvent({.type = down ? platform::Event::Type::MouseDown : platform::Event::Type::MouseUp, .mouseButton = MouseButton::Left}, viewport);
        virtualInput.setButton("jump", down);
        pads[0].presses[static_cast<std::size_t>(GamepadButton::South)] += down ? 1U : 0U;
    };
    const auto frame = [&](auto read) {
        pads[0].buttons[static_cast<std::size_t>(GamepadButton::South)] = held;
        input.updateGamepads(pads);
        virtualInput.beginFrame();
        actions.update(input, virtualInput, false);
        input.endFrame();
        std::string result;
        for (const std::string name : {"key:enter", "mouse:left", "button:south", "virtual:jump"}) {
            result += (actions.*read)(name) ? "1" : "0";
        }

        return result;
    };
    // clang-format on
    EXPECT_EQ(frame(&ActionMap::isDown), "0000");

    change(true);
    change(false);
    EXPECT_EQ(frame(&ActionMap::isPressed), "1111");
    change(true);
    EXPECT_EQ(frame(&ActionMap::isPressed), "1111");
    EXPECT_EQ(frame(&ActionMap::isPressed), "0000");
    EXPECT_TRUE(actions.isDown("virtual:jump"));

    // A press that goes on past a lift within one frame counts once.
    change(false);
    change(true);
    EXPECT_EQ(frame(&ActionMap::isPressed), "1111");
    EXPECT_EQ(frame(&ActionMap::isPressed), "0000");
    change(false);
    EXPECT_EQ(frame(&ActionMap::isReleased), "1111");
}

TEST_F(ActionMapTest, DeliversEachPressToExactlyOneFixedStep) {
    ActionMap actions;
    actions.define({.name = "jump", .type = ActionMap::Action::Type::Button, .bindings = {test::ActionBindings::parse("virtual:jump")}});
    Input input;
    VirtualInput virtualInput;
    // clang-format off
    const auto frame = [&](bool down) {
        virtualInput.setButton("jump", down);
        actions.update(input, virtualInput, false);
    };
    // clang-format on

    // A press in a frame that runs no step reaches the first step of the next frame, and only that one.
    frame(true);
    EXPECT_FALSE(actions.isStepPressed("jump"));
    frame(true);
    actions.beginStep(1.0F / 30.0F);
    EXPECT_TRUE(actions.isStepPressed("jump"));
    EXPECT_TRUE(actions.isStepDown("jump"));
    actions.beginStep(1.0F / 30.0F);
    EXPECT_FALSE(actions.isStepPressed("jump"));
    EXPECT_TRUE(actions.isStepDown("jump"));

    // A tap within one frame holds the action for one step and releases it in the next one.
    frame(false);
    actions.beginStep(1.0F / 30.0F);
    EXPECT_TRUE(actions.isStepReleased("jump"));
    frame(true);
    frame(false);
    actions.beginStep(1.0F / 30.0F);
    EXPECT_TRUE(actions.isStepPressed("jump"));
    EXPECT_TRUE(actions.isStepDown("jump"));
    EXPECT_FALSE(actions.isStepReleased("jump"));
    actions.beginStep(1.0F / 30.0F);
    EXPECT_FALSE(actions.isStepDown("jump"));
    EXPECT_TRUE(actions.isStepReleased("jump"));
    actions.beginStep(1.0F / 30.0F);
    EXPECT_FALSE(actions.isStepReleased("jump"));

    // Blocked input drops the edges that no step saw yet.
    frame(true);
    actions.update(input, virtualInput, true);
    actions.beginStep(1.0F / 30.0F);
    EXPECT_FALSE(actions.isStepPressed("jump"));
    EXPECT_FALSE(actions.isStepDown("missing"));
}

TEST_F(ActionMapTest, ConsumesEachPressOnceWithinItsBuffer) {
    ActionMap actions;
    actions.load(core::Json::parse(R"({"actions": [{"name": "jump", "type": "button", "bindings": ["virtual:jump"], "buffer": 0.1}, {"name": "fire", "type": "button", "bindings": ["virtual:fire"]}]})"));
    EXPECT_EQ(actions.save().at("actions").at(0).at("buffer"), 0.1);
    EXPECT_FALSE(actions.save().at("actions").at(1).contains("buffer"));
    Input input;
    VirtualInput virtualInput;
    virtualInput.setButton("jump", true);
    virtualInput.setButton("fire", true);
    actions.update(input, virtualInput, false);

    // A press waits for the first step after it, and the buffer keeps it for its seconds of steps beyond that one.
    constexpr float kStep = 1.0F / 60.0F;
    actions.beginStep(kStep);
    actions.beginStep(kStep);
    EXPECT_FALSE(actions.consumePress("fire"));

    for (int step = 0; step < 5; ++step) {
        actions.beginStep(kStep);
    }

    EXPECT_TRUE(actions.consumePress("jump"));
    EXPECT_FALSE(actions.consumePress("jump"));

    virtualInput.clear();
    actions.update(input, virtualInput, false);
    virtualInput.setButton("jump", true);
    actions.update(input, virtualInput, false);
    for (int step = 0; step < 8; ++step) {
        actions.beginStep(kStep);
    }

    EXPECT_FALSE(actions.consumePress("jump"));

    // clang-format off
    const auto message = [&actions](const char* document) {
        try {
            actions.load(core::Json::parse(document));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(message(R"({"actions": [{"name": "jump", "type": "button", "buffer": -1}]})"), "The buffer of an action must be a number of seconds from 0.");
    EXPECT_EQ(message(R"({"actions": [{"name": "jump", "type": "button", "buffer": "long"}]})"), "The buffer of an action must be a number of seconds from 0.");
}

TEST_F(ActionMapTest, EachMapReadsOnlyItsDevices) {
    const core::Json document = core::Json::parse(R"({"actions": [{"name": "jump", "type": "button", "bindings": ["key:space", "button:south", "virtual:jump"]}, {"name": "move", "type": "vector", "bindings": ["stick:left"]}]})");
    ActionMaps maps;
    const std::shared_ptr<ActionMap> keyboard = maps.create({.mouse = false, .gamepads = ActionMap::Devices::Gamepads::None, .virtualPrefix = "touch."});
    std::shared_ptr<ActionMap> second = maps.create({.keyboard = false, .mouse = false, .gamepads = ActionMap::Devices::Gamepads::One, .gamepad = 1, .virtualControls = false});
    const std::shared_ptr<ActionMap> eighth = maps.create({.keyboard = false, .gamepads = ActionMap::Devices::Gamepads::One, .gamepad = 7, .virtualControls = false});

    for (const auto& map : {maps.getDefault(), keyboard, second, eighth}) {
        map->load(document);
    }

    EXPECT_EQ(maps.size(), 4U);

    Input input;
    VirtualInput virtualInput;
    std::array<GamepadState, Input::kMaxGamepads> pads{};
    pads[1] = makeGamepad(GamepadButton::South, 1.0F);
    input.updateGamepads(pads);
    maps.update(input, virtualInput, false);
    EXPECT_TRUE(maps.getDefault()->isDown("jump"));
    EXPECT_FALSE(keyboard->isDown("jump"));
    EXPECT_TRUE(second->isDown("jump"));
    EXPECT_NEAR(second->getVector("move").x, 1.0F, 1e-5F);
    EXPECT_FALSE(eighth->isDown("jump"));

    // The last of the eight gamepads drives only its own map, and the virtual controls reach the map whose prefix they carry.
    pads[1] = {};
    pads[7] = makeGamepad(GamepadButton::South);
    input.updateGamepads(pads);
    virtualInput.setButton("touch.jump", true);
    maps.update(input, virtualInput, false);
    EXPECT_TRUE(eighth->isPressed("jump"));
    EXPECT_FALSE(second->isDown("jump"));
    EXPECT_TRUE(keyboard->isPressed("jump"));
    virtualInput.setButton("jump", true);
    maps.update(input, virtualInput, false);
    EXPECT_FALSE(second->isDown("jump"));

    // The presses that the UI captures stay away from every map, and a map nobody holds leaves at the next update.
    ActionMap::Capture capture;
    capture.buttons.set(static_cast<std::size_t>(GamepadButton::South));
    capture.gamepads.set();
    maps.setCapture(capture);
    pads[7] = {};
    input.updateGamepads(pads);
    maps.update(input, virtualInput, false);
    pads[7] = makeGamepad(GamepadButton::South);
    input.updateGamepads(pads);
    maps.update(input, virtualInput, false);
    EXPECT_FALSE(eighth->isDown("jump"));
    const std::weak_ptr<ActionMap> released = second;
    second.reset();
    maps.update(input, virtualInput, false);
    EXPECT_TRUE(released.expired());
    EXPECT_EQ(maps.size(), 3U);
    EXPECT_THROW(keyboard->setDevices({.gamepads = ActionMap::Devices::Gamepads::One, .gamepad = Input::kMaxGamepads}), std::invalid_argument);
}

TEST_F(ActionMapTest, RejectsInvalidDocuments) {
    ActionMap actions;
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": [{"name": "a", "type": "trigger"}]})")), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": [{"name": "a", "type": "button", "bindings": ["key:nope"]}]})")), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"other": []})")), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": [{"name": "a", "type": "button", "binding": ["key:a"]}]})")), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": []})").at("actions")), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": {"jump": {}}})")), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": [{"name": "a", "type": "button", "bindings": [7]}]})")), std::invalid_argument);
    EXPECT_NO_THROW(actions.load(core::Json::parse(R"({"actions": {}})")));

    // Every binding list must be one the action type reads.
    // clang-format off
    const auto message = [&actions](const char* document) {
        try {
            actions.load(core::Json::parse(document));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(message(R"({"actions": [{"name": "jump", "type": "button", "bindings": ["key:space"], "positive": ["key:w"]}]})"), "The button action \"jump\" does not read \"positive\".");
    EXPECT_EQ(message(R"({"actions": [{"name": "zoom", "type": "axis", "bindings": ["key:q"]}]})"), "The axis action \"zoom\" does not read \"bindings\".");
    EXPECT_EQ(message(R"({"actions": [{"name": "move", "type": "vector", "negative": ["key:s"]}]})"), "The vector action \"move\" does not read \"negative\".");
    EXPECT_EQ(message(R"({"actions": [{"name": "move", "type": "vector", "bindings": ["stick:left", "key:w"]}]})"), "The vector action \"move\" takes only sticks in \"bindings\", not \"key:w\".");
    EXPECT_EQ(message(R"({"actions": [{"name": "jump", "type": "button"}, {"name": "jump", "type": "axis"}]})"), "The action name \"jump\" is used by more than one action.");
    EXPECT_THROW(actions.define({.name = "fire", .type = ActionMap::Action::Type::Button, .up = {test::ActionBindings::parse("key:w")}}), std::invalid_argument);
    EXPECT_EQ(actions.findAction("fire"), nullptr);
}

// A trigger of a plugin decides with the number that the map keeps for the action, here a charge that fires as the key lets go after it stayed down for the seconds of the action, and an action whose trigger left fails with a sentence that names it.
TEST_F(ActionMapTest, ATriggerOfAPluginTurnsTheBindingsIntoPresses) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "actions": [
            {"name": "special", "type": "button", "bindings": ["key:space"], "trigger": {"type": "fighting.charge", "seconds": 0.5}}
        ]
    })");
    // clang-format on
    ActionMap actions;
    actions.load(document);
    EXPECT_EQ(actions.save(), document);

    Input input;
    VirtualInput virtualInput;
    core::LifetimeSource plugin;
    // clang-format off
    input.getTriggers().add("fighting.charge", [](const Triggers::Frame& frame) {
        return Triggers::Press{.down = !frame.bound && frame.memory >= frame.seconds, .memory = frame.bound ? frame.boundSeconds : 0.0};
    }, plugin.getLifetime());
    // clang-format on
    const graphics::Viewport viewport = makeIdentityViewport();
    // clang-format off
    const auto frame = [&](float seconds) {
        input.advance(seconds);
        actions.update(input, virtualInput, false);
        input.endFrame();
    };
    // clang-format on

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    frame(0.1F);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::Space), viewport);
    frame(0.1F);
    EXPECT_FALSE(actions.isDown("special"));

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    frame(0.1F);
    frame(0.3F);
    frame(0.3F);
    EXPECT_FALSE(actions.isDown("special"));
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::Space), viewport);
    frame(0.1F);
    EXPECT_TRUE(actions.isPressed("special"));
    EXPECT_EQ(actions.getValue("special"), 1.0F);
    frame(0.1F);
    EXPECT_TRUE(actions.isReleased("special"));

    plugin.end();
    EXPECT_THROW(actions.update(input, virtualInput, false), std::runtime_error);
    EXPECT_THROW(static_cast<void>(input.getTriggers().add("charge", {}, {})), std::invalid_argument);
    EXPECT_THROW(actions.load(core::Json::parse(R"({"actions": [{"name": "a", "type": "axis", "positive": ["key:a"], "trigger": {"type": "fighting.charge"}}]})")), std::invalid_argument);
}

// Each trigger turns the same key into presses of its own: a hold once the key stayed down long enough, a tap and a release as the key lets go, a double tap at the second press and a chord only while the action it names is down too.
TEST_F(ActionMapTest, TriggersTurnTheBindingsIntoPressesOfTheirOwn) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "actions": [
            {"name": "aim", "type": "button", "bindings": ["key:a"]},
            {"name": "charge", "type": "button", "bindings": ["key:space"], "trigger": {"type": "hold", "seconds": 0.5}},
            {"name": "jab", "type": "button", "bindings": ["key:space"], "trigger": {"type": "tap", "seconds": 0.2}},
            {"name": "throw", "type": "button", "bindings": ["key:space"], "trigger": {"type": "release"}},
            {"name": "dash", "type": "button", "bindings": ["key:space"], "trigger": {"type": "doubleTap", "seconds": 0.3}},
            {"name": "shoot", "type": "button", "bindings": ["key:space"], "trigger": {"type": "chord", "actions": ["aim"]}}
        ]
    })");
    // clang-format on
    ActionMap actions;
    actions.load(document);
    EXPECT_EQ(actions.save(), document);

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    // clang-format off
    const auto frame = [&](float seconds) {
        input.advance(seconds);
        actions.update(input, virtualInput, false);
        input.endFrame();
    };
    // clang-format on

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    frame(0.1F);
    EXPECT_FALSE(actions.isDown("charge"));
    EXPECT_FALSE(actions.isDown("shoot"));
    frame(0.3F);
    frame(0.3F);
    EXPECT_TRUE(actions.isPressed("charge"));

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::Space), viewport);
    frame(0.1F);
    EXPECT_TRUE(actions.isReleased("charge"));
    EXPECT_TRUE(actions.isPressed("throw"));
    EXPECT_FALSE(actions.isPressed("jab"));
    frame(0.1F);
    EXPECT_TRUE(actions.isReleased("throw"));

    // Two short taps: each is a tap, and the second press is a double tap.
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    frame(0.1F);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::Space), viewport);
    frame(0.1F);
    EXPECT_TRUE(actions.isPressed("jab"));
    EXPECT_FALSE(actions.isDown("dash"));
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    frame(0.1F);
    EXPECT_TRUE(actions.isPressed("dash"));

    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::A), viewport);
    frame(0.1F);
    EXPECT_TRUE(actions.isPressed("shoot"));
    EXPECT_FLOAT_EQ(actions.getValue("shoot"), 1.0F);

    const std::array<std::string_view, 4> invalid{
        R"({"name": "a", "type": "button", "trigger": {"type": "hold"}})",
        R"({"name": "a", "type": "button", "trigger": {"type": "chord", "actions": ["a"]}})",
        R"({"name": "a", "type": "axis", "trigger": {"type": "tap", "seconds": 0.2}})",
        R"({"name": "a", "type": "button", "trigger": {"type": "swipe"}})",
    };
    for (const std::string_view entry : invalid) {
        EXPECT_THROW(actions.define(ActionMap::Action::fromJson(core::Json::parse(entry))), std::invalid_argument) << entry;
    }
}

// Input that a scene change holds back and a context that turns off are no release of the bindings, so a drawn bow never shoots as the scene leaves.
TEST_F(ActionMapTest, TriggersOfALetGoWaitWhileTheInputIsHeldBack) {
    // clang-format off
    ActionMap actions;
    actions.load(core::Json::parse(R"({
        "contexts": [{"name": "hunting"}],
        "actions": [
            {"name": "shoot", "type": "button", "bindings": ["key:space"], "context": "hunting", "trigger": {"type": "release"}},
            {"name": "poke", "type": "button", "bindings": ["key:space"], "context": "hunting", "trigger": {"type": "tap", "seconds": 1}}
        ]
    })"));
    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    int shots = 0;
    haylen::core::LifetimeSource owner;
    for (const ActionEvent event : {ActionEvent::Pressed, ActionEvent::Released}) {
        actions.on(event, [&shots](const ActionMap::Edge&) { ++shots; }, owner.getLifetime());
    }
    const auto frame = [&](std::optional<platform::Event::Type> key, bool blocked) {
        if (key) {
            input.handleEvent(makeKeyEvent(*key, Key::Space), viewport);
        }
        input.advance(0.1F);
        actions.update(input, virtualInput, blocked);
        EXPECT_TRUE(actions.notify().empty());
        input.endFrame();
    };
    // clang-format on

    frame(platform::Event::Type::KeyDown, false);
    frame(std::nullopt, true);
    EXPECT_FALSE(actions.isDown("shoot"));
    frame(platform::Event::Type::KeyUp, false);
    frame(std::nullopt, false);

    frame(platform::Event::Type::KeyDown, false);
    actions.setContext({.name = "hunting", .enabled = false});
    frame(std::nullopt, false);
    actions.setContext({.name = "hunting"});
    frame(platform::Event::Type::KeyUp, false);
    EXPECT_EQ(shots, 0);

    frame(platform::Event::Type::KeyDown, false);
    frame(platform::Event::Type::KeyUp, false);
    EXPECT_EQ(shots, 2);
}

// The context of a higher priority takes the controls it binds from the contexts under it while it is enabled, a disabled context reads as up, and an action whose control changed hands waits for the key to let go.
TEST_F(ActionMapTest, ContextsOfAHigherPriorityTakeTheControlsTheyBind) {
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "contexts": [{"name": "walking", "priority": 0, "enabled": true}, {"name": "driving", "priority": 10, "enabled": false}],
        "actions": [
            {"name": "jump", "type": "button", "bindings": ["key:space"], "context": "walking"},
            {"name": "crouch", "type": "button", "bindings": ["key:c"], "context": "walking"},
            {"name": "brake", "type": "button", "bindings": ["key:space"], "context": "driving"}
        ]
    })");
    // clang-format on
    ActionMap actions;
    actions.load(document);
    EXPECT_EQ(actions.save(), document);

    Input input;
    VirtualInput virtualInput;
    const graphics::Viewport viewport = makeIdentityViewport();
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::C), viewport);
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isDown("jump"));
    EXPECT_FALSE(actions.isDown("brake"));

    actions.setContext({.name = "driving", .priority = 10, .enabled = true});
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isReleased("jump"));
    EXPECT_FALSE(actions.isDown("brake"));
    EXPECT_TRUE(actions.isDown("crouch"));

    input.endFrame();
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyUp, Key::Space), viewport);
    actions.update(input, virtualInput, false);
    input.endFrame();
    input.handleEvent(makeKeyEvent(platform::Event::Type::KeyDown, Key::Space), viewport);
    actions.update(input, virtualInput, false);
    EXPECT_TRUE(actions.isPressed("brake"));
    EXPECT_FALSE(actions.isDown("jump"));

    EXPECT_THROW(actions.removeContext("driving"), std::invalid_argument);
    EXPECT_THROW(actions.define(ActionMap::Action::fromJson(core::Json::parse(R"({"name": "fly", "type": "button", "context": "flying"})"))), std::invalid_argument);
}

} // namespace haylen::input
