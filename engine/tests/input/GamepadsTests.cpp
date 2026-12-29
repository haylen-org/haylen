#include <gtest/gtest.h>

#include <array>
#include <functional>
#include <optional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Gamepads.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/VirtualGamepadProvider.hpp"
#include "haylen/input/VirtualGamepadsClient.hpp"
#include "haylen/platform/GamepadLabels.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The virtual gamepads that plugins add through `haylen.input.VirtualGamepads`, such as the controller of a remote control: the app reads each one as a gamepad next to those of the platform, whatever thread its plugin writes from, and rumbles it through its plugin.
class GamepadsTest : public ::testing::Test {
  protected:
    // A remote control that records the rumbles that reach it.
    class Remote final : public VirtualGamepadProvider {
      public:
        void rumble(const platform::Rumble& rumble) override {
            rumbles.push_back({rumble.low, rumble.high, rumble.duration});
        }

        std::vector<std::array<float, 3>> rumbles;
    };

    void SetUp() override {
        engine = &fixture.engine();
        virtualGamepads = VirtualGamepadsClient(engine->findObject(core::Names::intern(VirtualGamepadsClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    [[nodiscard]] HaylenHandle addRemote() {
        return virtualGamepads.add(remote.getClient(), {.name = "Remote", .labels = platform::GamepadLabels::Shapes}, owner);
    }

    [[nodiscard]] const Input& input() const {
        return engine->getService<Input>();
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    test::EngineFixture fixture;
    core::Engine* engine = nullptr;
    VirtualGamepadsClient virtualGamepads;
    core::LifetimesClient lifetimes;
    HaylenOwner owner = 0;
    Remote remote;
};

// A virtual gamepad takes the first gamepad that the platform leaves free, a gamepad of the platform keeps its own slot while it is free and takes another one while the virtual gamepad holds it, and the rumbles of the app reach the plugin or the platform of each gamepad.
TEST_F(GamepadsTest, ReadsAVirtualGamepadNextToTheGamepadsOfThePlatform) {
    fixture.device().setGamepad(0, GamepadState{.connected = true, .name = "Platform"});
    fixture.frames(1);
    const HaylenHandle id = addRemote();
    EXPECT_EQ(virtualGamepads.getGamepad(id), 0U);

    // clang-format off
    std::thread plugin([this, id] {
        std::array<bool, 1> buttons{true};
        std::array<float, 1> axes{-0.5F};
        virtualGamepads.write(id, {.buttons = buttons, .axes = axes});
    });
    // clang-format on
    plugin.join();
    fixture.frames(1);
    EXPECT_EQ(virtualGamepads.getGamepad(id), 2U);
    const GamepadState& pad = input().getGamepad(1);
    EXPECT_TRUE(pad.connected);
    EXPECT_EQ(pad.name, "Remote");
    EXPECT_EQ(pad.labels, platform::GamepadLabels::Shapes);
    EXPECT_TRUE(input().isGamepadDown(1, GamepadButton::South));
    EXPECT_FALSE(input().isGamepadDown(1, GamepadButton::East));
    EXPECT_FLOAT_EQ(pad.axes[0], -0.5F);

    fixture.device().setGamepad(1, GamepadState{.connected = true, .name = "Second"});
    fixture.frames(1);
    EXPECT_EQ(input().getGamepad(1).name, "Remote");
    EXPECT_EQ(input().getGamepad(2).name, "Second");

    Gamepads& gamepads = engine->getService<Gamepads>();
    gamepads.rumble(1, {.low = 0.5F, .high = 0.25F, .duration = 1.0F});
    gamepads.rumble(2, {.low = 0.75F, .duration = 0.5F});
    ASSERT_EQ(remote.rumbles.size(), 1U);
    EXPECT_EQ(remote.rumbles[0], (std::array<float, 3>{0.5F, 0.25F, 1.0F}));
    ASSERT_EQ(fixture.device().getRumbles().size(), 1U);
    EXPECT_EQ(fixture.device().getRumbles()[0].index, 1U);

    // Losing the focus stops every gamepad that rumbled.
    engine->handleEvent({.type = platform::Event::Type::FocusLost});
    ASSERT_EQ(remote.rumbles.size(), 2U);
    EXPECT_EQ(remote.rumbles[1], (std::array<float, 3>{0.0F, 0.0F, 0.0F}));
    ASSERT_EQ(fixture.device().getRumbles().size(), 2U);

    // A removed gamepad leaves in the next frame, and its place stays empty for that frame, so the app hears it leave before another gamepad takes it.
    virtualGamepads.remove(id);
    const HaylenHandle another = addRemote();
    fixture.frames(1);
    EXPECT_FALSE(input().getGamepad(1).connected);
    EXPECT_EQ(input().getGamepad(2).name, "Second");
    EXPECT_EQ(virtualGamepads.getGamepad(another), 4U);
    EXPECT_EQ(resultOf([&] { static_cast<void>(virtualGamepads.getGamepad(id)); }), HAYLEN_RESULT_STALE);
}

TEST_F(GamepadsTest, HearsATapThatAPluginWroteBetweenTwoFrames) {
    const HaylenHandle id = addRemote();
    fixture.frames(2);
    for (const bool down : {true, false}) {
        const std::array<bool, 1> buttons{down};
        virtualGamepads.write(id, {.buttons = buttons});
    }

    const input::GamepadButton south = GamepadButton::South;
    const std::uint32_t before = input().getGamepad(0).presses[static_cast<std::size_t>(south)];
    fixture.frames(1);
    EXPECT_EQ(input().getGamepad(0).presses[static_cast<std::size_t>(south)], before + 1);
    EXPECT_FALSE(input().isGamepadDown(0, south));
}

// A gamepad whose function fails as the app loses the focus keeps no other one rumbling and no key held.
TEST_F(GamepadsTest, StopsEveryGamepadWhenOneOfThemFails) {
    Gamepads& gamepads = engine->getService<Gamepads>();
    // clang-format off
    static_cast<void>(gamepads.add({.name = "Broken", .labels = platform::GamepadLabels::Unknown, .rumble = [](const platform::Rumble& rumble) {
        if (rumble.low == 0.0F) {
            throw std::runtime_error("The motors of the test do not stop.");
        }
    }}, {}));
    // clang-format on
    static_cast<void>(addRemote());
    fixture.frames(1);
    gamepads.rumble(0, {.low = 1.0F, .duration = 1.0F});
    gamepads.rumble(1, {.low = 1.0F, .duration = 1.0F});
    engine->handleEvent({.type = platform::Event::Type::KeyDown, .key = Key::A});

    engine->handleEvent({.type = platform::Event::Type::FocusLost});
    EXPECT_FALSE(input().isKeyDown(Key::A));
    ASSERT_EQ(remote.rumbles.size(), 2U);
    EXPECT_EQ(gamepads.takeFailures().size(), 1U);
}

// A gamepad leaves with its owner, and a state with an axis outside its range, more buttons than a gamepad has or a gamepad that left is refused.
TEST_F(GamepadsTest, RefusesAStateOutsideTheGamepadAndLeavesWithItsOwner) {
    const HaylenHandle id = addRemote();
    const std::array<float, 6> outside{0.0F, 0.0F, 0.0F, 0.0F, -0.5F, 0.0F};
    EXPECT_EQ(resultOf([&] { virtualGamepads.write(id, {.buttons = {}, .axes = outside}); }), HAYLEN_RESULT_INVALID);
    const std::array<bool, 16> buttons{};
    EXPECT_EQ(resultOf([&] { virtualGamepads.write(id, {.buttons = buttons, .axes = {}}); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { virtualGamepads.add(remote.getClient(), {.name = "Odd", .labels = static_cast<platform::GamepadLabels>(9)}, owner); }), HAYLEN_RESULT_INVALID);

    fixture.frames(1);
    EXPECT_EQ(input().getGamepad(0).name, "Remote");

    lifetimes.end(owner);
    owner = lifetimes.create({.parent = 0, .next = nullptr});
    fixture.frames(1);
    EXPECT_FALSE(input().getGamepad(0).connected);
    EXPECT_EQ(resultOf([&] { virtualGamepads.write(id, {.buttons = {}, .axes = {}}); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { virtualGamepads.remove(id); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::input
