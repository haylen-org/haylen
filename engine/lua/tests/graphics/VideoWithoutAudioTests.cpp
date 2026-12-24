#include <gtest/gtest.h>

#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#include "haylen/io/PackageReader.hpp"
#include "runtime/headless/Device.hpp"
#include "support/FakeVideoDecoder.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics {

// An app that leaves the audio of the engine out in its `haylen.json`, whose videos have a decoder with sound.
class VideoWithoutAudioTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        fixture.device().setVideoOpener([log = log](std::shared_ptr<haylen::io::PackageReader>, std::string_view) -> std::unique_ptr<haylen::platform::NativeVideoDecoder> {
            return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
        });
        // clang-format on
    }

    std::shared_ptr<test::FakeVideoDecoder::Log> log = std::make_shared<test::FakeVideoDecoder::Log>();
    test::LuaFixture fixture{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.audio"]}})"}, {"content/videos/sign.mp4", "not a real video"}}};
};

// An app that leaves out the audio still shows its videos, which play as files without a sound track.
TEST_F(VideoWithoutAudioTest, PlaysAsAFileWithoutASoundTrack) {
    fixture.runLua("sign = require('haylen.video').load('videos/sign.mp4', {bus = 'missing', autoplay = true, volume = 0.5}) sign:on('complete', function() ended = true end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return std::stod(fixture.lua("return sign.time")) > 0.0; }));
    const double before = std::stod(fixture.lua("return sign.time"));
    fixture.frames(6);
    EXPECT_NEAR(std::stod(fixture.lua("return sign.time")) - before, 6.0 / 60.0, 0.001);
    fixture.runLua("sign:pause() sign:play()");
    EXPECT_EQ(fixture.lua("return tostring(sign.playing)"), "true");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(ended)") == "true"; }));
    const std::scoped_lock lock(log->mutex);
    EXPECT_EQ(log->soundTime, 0.0);
}

} // namespace haylen::lua::graphics
