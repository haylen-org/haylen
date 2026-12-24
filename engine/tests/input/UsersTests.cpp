#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Users.hpp"
#include "haylen/input/UsersClient.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The players of a local multiplayer app, each paired with a gamepad of its own: each reads the actions of its gamepad alone, hears when its gamepad leaves and comes back, and lasts until its owner ends.
class UsersTest : public ::testing::Test {
  protected:
    void SetUp() override {
        engine = &fixture.engine();
        fixture.device().setGamepad(0, GamepadState{.connected = true});
        fixture.device().setGamepad(1, GamepadState{.connected = true});
        fixture.frames(1);
    }

    [[nodiscard]] Users& users() const {
        return engine->getService<ActionMaps>().getUsers();
    }

    template <typename Client> [[nodiscard]] Client find() const {
        return Client(engine->findObject(core::Names::intern(Client::kName)));
    }

    // Records the users and gamepads of an event of the users that a plugin hears through the contract while the owner lives.
    template <typename Event, typename Form> void listen(std::vector<std::string>& heard, std::string_view word, HaylenOwner listener) const {
        const std::uint32_t type = find<core::TypesClient>().find(Event::kName);
        // clang-format off
        find<core::EventsClient>().listen(type, core::ContractCallback::make<core::EventsClient::Delivery>([&heard, word](const core::EventsClient::Delivery& delivery) {
            const Event event = Event::fromC(*static_cast<const Form*>(delivery.event.pointer));
            heard.push_back(std::string(word) + " " + std::to_string(event.user) + " " + std::to_string(event.gamepad));
        }), {.owner = listener, .priority = 0, .channel = "", .next = nullptr});
        // clang-format on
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
        fixture.device().setGamepad(gamepad, state);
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

    // The touch controls of one player drive no other, so each user that reads them has a prefix of its own.
    const ActionMap::Devices touch{.keyboard = false, .mouse = false, .gamepads = ActionMap::Devices::Gamepads::None, .virtualPrefix = "left."};
    static_cast<void>(users().add(map(touch), input(), owner.getLifetime()));
    EXPECT_THROW(users().add(map(touch), input(), {}), std::invalid_argument);
    EXPECT_NO_THROW(users().add(map({.keyboard = false, .mouse = false, .gamepads = ActionMap::Devices::Gamepads::None, .virtualPrefix = "right."}), input(), owner.getLifetime()));
}

// A game that removes its players as the first gamepad leaves hears of no player that is gone, and the gamepad of a player whose scene ended is free for the player of the next scene in the same frame.
TEST_F(UsersTest, FreesTheDevicesOfTheUsersThatLeave) {
    core::LifetimeSource scene;
    static_cast<void>(users().add(map(pairing(0)), input(), scene.getLifetime()));
    scene.end();
    EXPECT_EQ(users().findGamepadUser(0), nullptr);

    const std::uint32_t first = users().add(map(pairing(0)), input(), owner.getLifetime()).id;
    const std::uint32_t second = users().add(map(pairing(1)), input(), owner.getLifetime()).id;
    const HaylenOwner plugin = find<core::LifetimesClient>().create({.parent = 0, .next = nullptr});
    int heard = 0;
    // clang-format off
    find<core::EventsClient>().listen(find<core::TypesClient>().find(UsersClient::UserDeviceLost::kName), core::ContractCallback::make<core::EventsClient::Delivery>([this, &heard, first, second](const core::EventsClient::Delivery&) {
        ++heard;
        users().remove(first);
        users().remove(second);
    }), {.owner = plugin, .priority = 0, .channel = "", .next = nullptr});
    // clang-format on

    fixture.device().setGamepad(0, GamepadState{});
    fixture.device().setGamepad(1, GamepadState{});
    fixture.frames(2);
    EXPECT_EQ(heard, 1);
    EXPECT_TRUE(users().getUsers().empty());
    find<core::LifetimesClient>().end(plugin);
}

// A plugin adds a user through the contract, which hears once that its gamepad left and once that a gamepad came back at its place, and the user leaves with its owner.
TEST_F(UsersTest, TellsAPluginThatTheGamepadOfItsUserLeftAndCameBack) {
    const core::LifetimesClient lifetimes = find<core::LifetimesClient>();
    const HaylenOwner plugin = lifetimes.create({.parent = 0, .next = nullptr});
    const UsersClient service = find<UsersClient>();
    const std::uint32_t id = service.add({.keyboard = false, .mouse = false, .gamepad = 2, .virtualControls = false, .virtualPrefix = {}}, plugin);
    EXPECT_EQ(service.getGamepadUser(2), id);
    EXPECT_EQ(service.getGamepadUser(1), 0U);
    std::vector<std::string> heard;
    listen<UsersClient::UserDeviceLost, HaylenInputUsersUserDeviceLost>(heard, "lost", plugin);
    listen<UsersClient::UserDeviceRegained, HaylenInputUsersUserDeviceRegained>(heard, "regained", plugin);

    fixture.device().setGamepad(1, GamepadState{});
    fixture.frames(2);
    EXPECT_TRUE(service.isLost(id));

    fixture.device().setGamepad(1, GamepadState{.connected = true});
    fixture.frames(2);
    const std::string number = std::to_string(id);
    EXPECT_EQ(heard, (std::vector<std::string>{"lost " + number + " 2", "regained " + number + " 2"}));
    EXPECT_FALSE(service.isLost(id));

    try {
        static_cast<void>(service.add({.keyboard = false, .mouse = false, .gamepad = 2, .virtualControls = false, .virtualPrefix = {}}, 0));
        ADD_FAILURE() << "A second user took the gamepad of the first one.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
    }

    lifetimes.end(plugin);
    fixture.frames(1);
    EXPECT_EQ(users().findUser(id), nullptr);
    EXPECT_THROW(static_cast<void>(service.isLost(id)), core::ContractError);
}

} // namespace haylen::input
