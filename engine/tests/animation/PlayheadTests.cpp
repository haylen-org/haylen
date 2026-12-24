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

} // namespace haylen::animation
