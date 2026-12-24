#include <gtest/gtest.h>

#include "haylen/animation/Loop.hpp"
#include "haylen/animation/Playhead.hpp"

namespace haylen::animation {

class PlayheadTest : public ::testing::Test {};

// An app that writes the loop mode in every frame changes nothing, so a clip that turned at its end goes on coming back.
TEST_F(PlayheadTest, KeepsItsWayWhenItsLoopModeIsSetAgain) {
    Playhead playhead;
    playhead.setLoop(Loop::PingPong);
    playhead.start(1.0F);
    for (int frame = 0; frame < 6; ++frame) {
        playhead.setLoop(Loop::PingPong);
        static_cast<void>(playhead.move(0.25F, {}));
    }

    EXPECT_FLOAT_EQ(playhead.getTime(), 0.5F);
}

// A door that opened once has its way back ahead of it as soon as its speed turns around, so an app that draws only while something moves draws it closing.
TEST_F(PlayheadTest, IsNoLongerFinishedOnceItTurnsAround) {
    Playhead playhead;
    playhead.setLoop(Loop::Once);
    playhead.start(1.0F);
    static_cast<void>(playhead.move(2.0F, {}));
    playhead.setSpeed(2.0F);
    EXPECT_TRUE(playhead.isFinished());
    playhead.setSpeed(-1.0F);
    EXPECT_FALSE(playhead.isFinished());
}

// The exit time of a state counts the passes of its clip, also of one that looped for months.
TEST_F(PlayheadTest, CountsWhatItPlayedAfterMonths) {
    Playhead playhead;
    playhead.start(1.0F);
    static_cast<void>(playhead.move(8'388'608.0F, {}));
    static_cast<void>(playhead.move(0.25F, {}));
    EXPECT_EQ(playhead.getElapsed(), 8'388'608.25);
}

} // namespace haylen::animation
