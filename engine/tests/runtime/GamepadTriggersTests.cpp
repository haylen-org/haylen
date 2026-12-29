#include <gtest/gtest.h>

#include <cstddef>
#include <initializer_list>

#include "haylen/input/GamepadAxis.hpp"
#include "runtime/GamepadTriggers.hpp"

namespace haylen::platform {

class GamepadTriggersTest : public ::testing::Test {
  protected:
    // Moves the right trigger through the values between two frames and returns what the next frame shows.
    float play(std::initializer_list<float> values) {
        for (const float value : values) {
            triggers.set(GamepadTriggers::Side::Right, value);
        }

        input::GamepadState state;
        triggers.take(state);
        EXPECT_FLOAT_EQ(state.axes[static_cast<std::size_t>(input::GamepadAxis::LeftTrigger)], 0.0F);
        return state.axes[static_cast<std::size_t>(input::GamepadAxis::RightTrigger)];
    }

    GamepadTriggers triggers;
};

TEST_F(GamepadTriggersTest, ShowsAPullThatEndsBeforeTheNextFrameForOneFrame) {
    EXPECT_FLOAT_EQ(play({0.4F, 0.9F, 0.3F, 0.0F}), 0.9F);
    EXPECT_FLOAT_EQ(play({}), 0.0F);
    EXPECT_FLOAT_EQ(play({}), 0.0F);
}

TEST_F(GamepadTriggersTest, ShowsTheReleaseBetweenTwoPullsForOneFrame) {
    EXPECT_FLOAT_EQ(play({0.9F}), 0.9F);
    EXPECT_FLOAT_EQ(play({0.0F, 1.0F}), 0.0F);
    EXPECT_FLOAT_EQ(play({}), 1.0F);
}

// A trigger that follows the finger shows where it is, so the gas of a car never lags a frame behind.
TEST_F(GamepadTriggersTest, FollowsATriggerThatMovesOneWay) {
    EXPECT_FLOAT_EQ(play({0.2F, 0.5F}), 0.5F);
    EXPECT_FLOAT_EQ(play({}), 0.5F);
    EXPECT_FLOAT_EQ(play({0.7F, 1.0F}), 1.0F);
    EXPECT_FLOAT_EQ(play({0.8F, 0.6F}), 0.6F);
    EXPECT_FLOAT_EQ(play({0.1F, 0.0F}), 0.0F);
}

} // namespace haylen::platform
