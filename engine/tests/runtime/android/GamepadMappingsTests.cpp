#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/input/GamepadAxis.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/GamepadState.hpp"
#include "haylen/input/Input.hpp"
#include "runtime/android/GamepadMappings.hpp"
#include "runtime/android/GamepadStates.hpp"

namespace haylen::platform::android {

// Reads the real list of controllers as Android does.
class AndroidGamepadMappingsTest : public ::testing::Test {
  protected:
    static std::vector<GamepadMappings::Axis> makeAxes(std::initializer_list<std::int32_t> ids) {
        std::vector<GamepadMappings::Axis> axes;
        for (const std::int32_t id : ids) {
            axes.push_back({.id = id});
        }
        return axes;
    }

    static bool button(const GamepadMapping::State& state, input::GamepadButton value) {
        return state.buttons.test(static_cast<std::size_t>(value));
    }

    static float axis(const GamepadMapping::State& state, input::GamepadAxis value) {
        return state.axes[static_cast<std::size_t>(value)];
    }

    // What a mapping makes of one key.
    static GamepadMapping::State press(const GamepadMapping& mapping, std::size_t key) {
        GamepadMapping::Report report{.buttons = {}, .axes = std::vector<float>(6, 0.0F)};
        report.buttons.set(key);
        return mapping.apply(report);
    }

    GamepadMappings mappings{core::EmbeddedFiles::getAndroidGamepadMappings()};
};

// Every line maps the two buttons that each controller of the list has to keys that it reports.
TEST_F(AndroidGamepadMappingsTest, ReadsEveryLineOfTheList) {
    const std::span<const std::uint8_t> bytes = core::EmbeddedFiles::getAndroidGamepadMappings();
    const std::string_view list(reinterpret_cast<const char*>(bytes.data()), bytes.size());
    std::size_t lines = 0;
    for (std::size_t begin = 0; begin < list.size();) {
        const std::size_t end = std::min(list.find('\n', begin), list.size());
        const std::string line(list.substr(begin, end - begin));
        begin = end + 1;
        if (line.empty()) {
            continue;
        }

        const GamepadMapping mapping = GamepadMapping::read(line);
        std::size_t south = 0;
        std::size_t east = 0;
        for (std::size_t key = 0; key < GamepadMapping::kButtons; ++key) {
            south += button(press(mapping, key), input::GamepadButton::South) ? 1U : 0U;
            east += button(press(mapping, key), input::GamepadButton::East) ? 1U : 0U;
        }
        EXPECT_EQ(south, 1U) << line;
        EXPECT_EQ(east, 1U) << line;
        ++lines;
    }
    EXPECT_GT(lines, 60U);
}

// The 8BitDo SF30 Pro reports the names on its buttons, so the lower one comes as B, and its triggers as the keys L2 and R2.
TEST_F(AndroidGamepadMappingsTest, PutsTheButtonsOfAControllerInTheirPlaces) {
    const std::optional<GamepadMapping> mapping = mappings.find({.vendor = 0x2DC8, .product = 0x6000, .keys = 0xFFFF, .axes = makeAxes({0, 1, 11, 14, 22, 23, 15, 16})});

    ASSERT_TRUE(mapping.has_value());
    EXPECT_TRUE(button(press(*mapping, 1), input::GamepadButton::South));
    EXPECT_TRUE(button(press(*mapping, 0), input::GamepadButton::East));
    EXPECT_TRUE(button(press(*mapping, 3), input::GamepadButton::West));
    EXPECT_FLOAT_EQ(axis(press(*mapping, 15), input::GamepadAxis::LeftTrigger), 1.0F);
    EXPECT_FLOAT_EQ(axis(press(*mapping, 16), input::GamepadAxis::RightTrigger), 1.0F);
}

// The ids alone never pick a line of a controller that has other keys, since a maker sells several models under one product.
TEST_F(AndroidGamepadMappingsTest, FindsAControllerByItsIdsAndWhatItHas) {
    GamepadMappings::Identity identity{.vendor = 0x045E, .product = 0x02E0, .keys = 0x7800, .axes = makeAxes({0, 1, 11, 14, 22, 23, 15, 16})};
    EXPECT_TRUE(mappings.find(identity).has_value());

    identity.keys = 0x0001;
    EXPECT_FALSE(mappings.find(identity).has_value());
}

TEST_F(AndroidGamepadMappingsTest, OrdersTheAxesAsTheListCountsThem) {
    std::vector<std::int32_t> ids;
    for (const GamepadMappings::Axis& found : GamepadMappings::order(makeAxes({11, 14, 22, 23, 0, 15, 16, 1, 12, 13}))) {
        ids.push_back(found.id);
    }
    EXPECT_EQ(ids, (std::vector<std::int32_t>{0, 1, 12, 13, 11, 14, 23, 22}));
}

TEST_F(AndroidGamepadMappingsTest, MapsHalvesTurnedAxesAndHats) {
    const GamepadMapping mapping = GamepadMapping::read("a:+a0,b:-a0,leftx:a1~,+rightx:b2,-rightx:b3,lefttrigger:a2,dpleft:h0.8,paddle1:b4,platform:Android,");
    GamepadMapping::State state = mapping.apply({.buttons = {}, .axes = {0.9F, 0.25F, -1.0F}});
    EXPECT_TRUE(button(state, input::GamepadButton::South));
    EXPECT_FALSE(button(state, input::GamepadButton::East));
    EXPECT_FLOAT_EQ(axis(state, input::GamepadAxis::LeftX), -0.25F);
    EXPECT_FLOAT_EQ(axis(state, input::GamepadAxis::RightX), 0.0F);
    EXPECT_FLOAT_EQ(axis(state, input::GamepadAxis::LeftTrigger), 0.0F);

    GamepadMapping::Report report{.buttons = {}, .axes = {-0.9F, 0.0F, 1.0F}};
    report.buttons.set(3);
    report.buttons.set(GamepadMapping::kDpadLeft);
    state = mapping.apply(report);
    EXPECT_FALSE(button(state, input::GamepadButton::South));
    EXPECT_TRUE(button(state, input::GamepadButton::East));
    EXPECT_TRUE(button(state, input::GamepadButton::DpadLeft));
    EXPECT_FLOAT_EQ(axis(state, input::GamepadAxis::RightX), -1.0F);
    EXPECT_FLOAT_EQ(axis(state, input::GamepadAxis::LeftTrigger), 1.0F);
}

// A trigger of Android goes from 0 to 1 while the list counts it as a whole axis, and the hat holds the directional pad.
TEST_F(AndroidGamepadMappingsTest, AMappedControllerReachesTheGameInItsPlaces) {
    GamepadStates controllers;
    controllers.add(7, {.name = "Pad", .mapping = GamepadMapping::read("a:b1,b:b0,dpup:b11,leftx:a0,lefttrigger:a1,"), .axes = {{.id = 0}, {.id = 17, .minimum = 0.0F, .maximum = 1.0F}}});
    ASSERT_NE(controllers.findMappedAxes(7), nullptr);

    std::array<input::GamepadState, input::Input::kMaxGamepads> states{};
    controllers.copyTo(states);
    EXPECT_FLOAT_EQ(states[0].axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)], 0.0F);

    controllers.pressMapped(7, 1, true);
    controllers.moveMapped(7, std::array{0.5F, 0.75F}, 0.0F, -1.0F);
    controllers.copyTo(states);
    EXPECT_TRUE(states[0].buttons[static_cast<std::size_t>(input::GamepadButton::South)]);
    EXPECT_TRUE(states[0].buttons[static_cast<std::size_t>(input::GamepadButton::DpadUp)]);
    EXPECT_FLOAT_EQ(states[0].axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)], 0.5F);
    EXPECT_FLOAT_EQ(states[0].axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)], 0.75F);

    controllers.releaseAxes();
    controllers.copyTo(states);
    EXPECT_TRUE(states[0].buttons[static_cast<std::size_t>(input::GamepadButton::South)]);
    EXPECT_FALSE(states[0].buttons[static_cast<std::size_t>(input::GamepadButton::DpadUp)]);
    EXPECT_FLOAT_EQ(states[0].axes[static_cast<std::size_t>(input::GamepadAxis::LeftX)], 0.0F);
}

} // namespace haylen::platform::android
