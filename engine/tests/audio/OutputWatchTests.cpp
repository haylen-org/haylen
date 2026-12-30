#include <gtest/gtest.h>

#include <cstdint>

#include "audio/OutputWatch.hpp"

namespace haylen::audio {

// Follows an output frame by frame. No machine of the tests has speakers that go away, so the tests say what the device of the system would.
class OutputWatchTest : public ::testing::Test {
  protected:
    static constexpr float kFrameSeconds = 1.0F / 60.0F;

    // Lets the seconds pass for an output, whose device asks for a block in each frame while `asks` holds, and tells whether it went away.
    bool pass(float seconds, bool plays, bool asks) {
        for (float elapsed = 0.0F; elapsed < seconds; elapsed += kFrameSeconds) {
            blocks += asks ? 1U : 0U;
            if (watch.isGone(plays, blocks, false, kFrameSeconds)) {
                return true;
            }
        }

        return false;
    }

    OutputWatch watch;
    std::uint32_t blocks = 0;
};

// The device of an output that rests stands still and asks for nothing, however long, and one that plays again has its whole time to ask for its first block.
TEST_F(OutputWatchTest, AnOutputThatRestsNeverCountsAsGone) {
    EXPECT_FALSE(pass(5.0F, true, true));
    EXPECT_FALSE(pass(2.0F, true, false));
    EXPECT_FALSE(pass(60.0F, false, false));
    EXPECT_FALSE(watch.isGone(false, blocks, true, kFrameSeconds));
    EXPECT_FALSE(pass(2.0F, true, false));
    EXPECT_FALSE(pass(5.0F, true, true));
}

TEST_F(OutputWatchTest, AnOutputThatAsksForNoSoundOrStopsByItselfIsGone) {
    EXPECT_FALSE(pass(1.0F, true, true));
    EXPECT_TRUE(pass(OutputWatch::kIdleSeconds + 0.1F, true, false));
    EXPECT_FALSE(pass(1.0F, true, true));
    EXPECT_TRUE(watch.isGone(true, ++blocks, true, kFrameSeconds));

    // The frame after a computer slept for an hour leaves the device the time to ask.
    EXPECT_FALSE(watch.isGone(true, ++blocks, false, kFrameSeconds));
    EXPECT_FALSE(watch.isGone(true, blocks, false, 3600.0F));
}

// An output that went away while it rested refuses to start with the next sound, and it opens again until it plays.
TEST_F(OutputWatchTest, AnOutputThatWentAwayOpensAgainUntilItPlays) {
    EXPECT_FALSE(watch.isRetryDue(60.0F));
    watch.lose();
    for (int attempt = 0; attempt < 3; ++attempt) {
        EXPECT_FALSE(watch.isRetryDue(OutputWatch::kRetrySeconds / 2.0F));
        EXPECT_TRUE(watch.isRetryDue(OutputWatch::kRetrySeconds / 2.0F));
    }

    EXPECT_TRUE(watch.recover());
    EXPECT_FALSE(watch.recover());
    EXPECT_FALSE(watch.isRetryDue(60.0F));
}

} // namespace haylen::audio
