#include <gtest/gtest.h>

#include <cstdint>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::animation3d {

// The clip players and pose batches that Lua makes keep an app that redraws on change drawing while they move, since the app updates them in its own update, and the app rests once they stop.
class Animation3DRedrawLuaTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(10);
        ASSERT_EQ(drawn(30), 0U);
        // clang-format off
        fixture.runLua(R"(
            animation3d = require('haylen.animation3d')
            m = require('haylen.math')
            clip = animation3d.newClip({name = 'raise', tracks = {animation3d.newTrack({target = 'Hand', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 1, 0}})}})
        )");
        // clang-format on
    }

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] std::uint64_t drawn(int count) {
        const std::uint64_t before = fixture.device().getGpu().getCommittedFrames();
        fixture.frames(count);
        return fixture.device().getGpu().getCommittedFrames() - before;
    }

    // The frames that an engine draws after the last change, so state that follows a frame behind shows.
    void settle() {
        fixture.frames(static_cast<int>(haylen::core::Engine::kSettleFrames) + 2);
    }

    test::LuaFixture fixture{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}};
};

TEST_F(Animation3DRedrawLuaTest, DrawsWhileAClipPlayerPlays) {
    fixture.runLua("player = animation3d.newClipPlayer(clip)");
    EXPECT_EQ(drawn(10), 10U);
    fixture.runLua("player.paused = true");
    settle();
    EXPECT_EQ(drawn(30), 0U);
}

TEST_F(Animation3DRedrawLuaTest, DrawsWhileAPoseBatchMoves) {
    fixture.runLua("local skeleton = animation3d.newSkeleton({{name = 'Hand'}}) batch = animation3d.newPoseBatch(animation3d.newSkin(skeleton, {{bone = 1, inverseBindMatrix = m.mat4()}})) batch:add(clip)");
    EXPECT_EQ(drawn(10), 10U);
    fixture.runLua("batch:setSpeed(1, 0)");
    settle();
    EXPECT_EQ(drawn(30), 0U);
}

} // namespace haylen::lua::animation3d
