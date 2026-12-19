#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Users.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The players of a local multiplayer app, each paired with a gamepad of its own: each reads the actions of its gamepad alone, hears when its gamepad leaves and comes back, and lasts until its owner ends.
class UsersTest : public ::testing::Test {
  protected:
    void SetUp() override {
        engine = &fixture.engine();
        fixture.host().setGamepad(0, GamepadState{.connected = true});
        fixture.host().setGamepad(1, GamepadState{.connected = true});
        fixture.frames(1);
    }

    [[nodiscard]] Users& users() const {
        return engine->getService<Users>();
    }

    [[nodiscard]] const Input& input() const {
        return engine->getService<Input>();
    }

    [[nodiscard]] static ActionMap::Devices pairing(std::size_t gamepad) {
        return {.keyboard = false, .mouse = false, .gamepads = ActionMap::Devices::Gamepads::One, .gamepad = gamepad, .virtualControls = false, .virtualPrefix = {}};
    }

    [[nodiscard]] std::shared_ptr<ActionMap> map(const ActionMap::Devices& devices) const {
        return engine->getService<ActionMaps>().create(devices);
    }

    [[nodiscard]] static ActionMap::Action jump() {
        ActionMap::Action action{.name = "jump"};
        action.bindings.push_back({.source = ActionMap::Binding::Source::GamepadButton, .gamepadButton = GamepadButton::South});
        return action;
    }

    void press(std::size_t gamepad) {
        GamepadState state{.connected = true};
        state.buttons[static_cast<std::size_t>(GamepadButton::South)] = true;
        fixture.host().setGamepad(gamepad, state);
    }

    test::EngineFixture fixture;
    core::Engine* engine = nullptr;
    core::LifetimeSource owner;
};

// Two users paired with two gamepads read the presses of their own gamepad alone, and a gamepad belongs to one user at a time.
TEST_F(UsersTest, PairsTwoUsersWithTwoGamepads) {
    const Users::User& first = users().add(map(pairing(0)), input(), owner.getLifetime());
    const std::uint32_t firstId = first.id;
    first.actions->define(jump());
    const Users::User& second = users().add(map(pairing(1)), input(), owner.getLifetime());
    const std::uint32_t secondId = second.id;
    second.actions->define(jump());
    EXPECT_NE(firstId, secondId);
    ASSERT_NE(users().findGamepadUser(1), nullptr);
    EXPECT_EQ(users().findGamepadUser(1)->id, secondId);
    EXPECT_EQ(users().findGamepadUser(2), nullptr);

    press(1);
    fixture.frames(1);
    ASSERT_NE(users().findUser(firstId), nullptr);
    ASSERT_NE(users().findUser(secondId), nullptr);
    EXPECT_FALSE(users().findUser(firstId)->actions->isPressed("jump"));
    EXPECT_TRUE(users().findUser(secondId)->actions->isPressed("jump"));

    EXPECT_THROW(users().add(map(pairing(1)), input(), {}), std::invalid_argument);
    EXPECT_THROW(users().pair(firstId, pairing(1), input()), std::invalid_argument);
    EXPECT_THROW(users().add(map(ActionMap::Devices{}), input(), {}), std::invalid_argument);

    const ActionMap::Devices keyboard{.keyboard = true, .mouse = true, .gamepads = ActionMap::Devices::Gamepads::None, .gamepad = 0, .virtualControls = false, .virtualPrefix = {}};
    users().pair(firstId, keyboard, input());
    EXPECT_EQ(users().findGamepadUser(0), nullptr);
    EXPECT_THROW(users().add(map(keyboard), input(), {}), std::invalid_argument);
}

// A user hears once that its gamepad left and once that a gamepad came back at its place, and leaves with its owner.
TEST_F(UsersTest, TellsAUserThatItsGamepadLeftAndCameBack) {
    const std::uint32_t id = users().add(map(pairing(1)), input(), owner.getLifetime()).id;
    std::vector<std::string> heard;
    core::EventBus& events = engine->getEvents();
    // clang-format off
    const core::ScopedConnection lost(events.on<Users::UserDeviceLost>([&heard](const Users::UserDeviceLost& event, core::EventBus::Event&) {
        heard.push_back("lost " + std::to_string(event.user) + " " + std::to_string(event.gamepad));
    }));
    const core::ScopedConnection regained(events.on<Users::UserDeviceRegained>([&heard](const Users::UserDeviceRegained& event, core::EventBus::Event&) {
        heard.push_back("regained " + std::to_string(event.user) + " " + std::to_string(event.gamepad));
    }));
    // clang-format on

    fixture.host().setGamepad(1, GamepadState{});
    fixture.frames(2);
    ASSERT_NE(users().findUser(id), nullptr);
    EXPECT_TRUE(users().findUser(id)->lost);

    fixture.host().setGamepad(1, GamepadState{.connected = true});
    fixture.frames(2);
    const std::string number = std::to_string(id);
    EXPECT_EQ(heard, (std::vector<std::string>{"lost " + number + " 2", "regained " + number + " 2"}));
    EXPECT_FALSE(users().findUser(id)->lost);

    owner.end();
    fixture.frames(1);
    EXPECT_EQ(users().findUser(id), nullptr);
    EXPECT_TRUE(users().getUsers().empty());
}

} // namespace haylen::input
