#include <gtest/gtest.h>

#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/graphics/TexturesClient.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/graphics/VideoValues.hpp"
#include "haylen/graphics/VideosClient.hpp"
#include "haylen/io/PackageReader.hpp"
#include "runtime/headless/Device.hpp"
#include "support/EngineFixture.hpp"
#include "support/FakeVideoDecoder.hpp"

namespace haylen::graphics {

// A plugin of any language plays the videos of the app through the contract alone.
class VideosServiceTest : public ::testing::Test {
  protected:
    VideosServiceTest() {
        // clang-format off
        fixture.device().setVideoOpener([this](std::shared_ptr<io::PackageReader>, std::string_view path) -> std::unique_ptr<platform::NativeVideoDecoder> {
            if (path == "videos/broken.mp4") {
                throw std::runtime_error("The file is no video this platform decodes.");
            }

            return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
        });
        // clang-format on
    }

    // A listener that writes the events that it hears and closes a video that failed.
    [[nodiscard]] HaylenCallback record() {
        // clang-format off
        return core::ContractCallback::make<VideosClient::Event>([this](const VideosClient::Event& event) {
            heard.emplace_back(core::EnumNames<VideosClient::EventKind>::name(event.kind));
            if (event.kind == VideosClient::EventKind::Failed) {
                heard.emplace_back(event.message);
                videos.close(video);
            }
        });
        // clang-format on
    }

    std::shared_ptr<test::FakeVideoDecoder::Log> log = std::make_shared<test::FakeVideoDecoder::Log>();
    test::EngineFixture fixture{{{"content/videos/intro.mp4", "not a real video"}, {"content/videos/broken.mp4", "broken"}}};
    VideosClient videos = fixture.engine().getClient<VideosClient>();
    HaylenHandle video = 0;
    std::vector<std::string> heard;
};

TEST_F(VideosServiceTest, PlaysAVideoIntoATextureUntilItsOwnerEnds) {
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    VideosClient::Options options = VideoValues::makeOptions();
    options.autoplay = true;
    video = videos.open("videos/intro.mp4", options, record(), owner);
    EXPECT_EQ(videos.getState(video).status, VideosClient::Status::Loading);

    ASSERT_TRUE(fixture.frameUntil([this] { return heard.size() == 2; }));
    EXPECT_EQ(heard, (std::vector<std::string>{"ready", "complete"}));
    const VideosClient::State state = videos.getState(video);
    EXPECT_TRUE(state.completed);
    EXPECT_EQ(state.width, 4U);
    EXPECT_DOUBLE_EQ(state.duration, 1.0);

    const auto textures = fixture.engine().getClient<TexturesClient>();
    const HaylenHandle texture = videos.getTexture(video, 0);
    EXPECT_EQ(textures.describe(texture).width, 4U);

    lifetimes.end(owner);
    EXPECT_THROW(videos.play(video), core::ContractError);
    EXPECT_EQ(fixture.engine().getService<VideoPlugin>().getVideoCount(), 0U);
    EXPECT_EQ(textures.describe(texture).width, 4U);
}

TEST_F(VideosServiceTest, TellsAVideoThatCannotPlayAndRefusesWrongValues) {
    video = videos.open("videos/broken.mp4", VideoValues::makeOptions(), record(), 0);
    ASSERT_TRUE(fixture.frameUntil([this] { return !heard.empty(); }));
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_NE(heard.back().find("The file is no video this platform decodes."), std::string::npos) << heard.back();
    EXPECT_THROW(static_cast<void>(videos.getState(video)), core::ContractError);

    VideosClient::Options options = VideoValues::makeOptions();
    options.bus = "missing";
    EXPECT_THROW(static_cast<void>(videos.open("videos/intro.mp4", options, {}, 0)), core::ContractError);
    EXPECT_THROW(static_cast<void>(videos.open("videos/intro.mp4", {}, {}, 0)), core::ContractError);
}

// A volume of 0 is silence, so the last step of a fade stays silent, and a refused value leaves the video as it plays.
TEST_F(VideosServiceTest, FadesAVideoToSilence) {
    video = videos.open("videos/intro.mp4", VideoValues::makeOptions(), {}, 0);
    VideosClient::Playback playback = videos.getState(video).playback;
    EXPECT_FLOAT_EQ(playback.volume, 1.0F);
    EXPECT_FLOAT_EQ(playback.speed, 1.0F);
    for (const float volume : {0.5F, 0.0F}) {
        playback.volume = volume;
        videos.setPlayback(video, playback);
        EXPECT_FLOAT_EQ(videos.getState(video).playback.volume, volume);
    }

    EXPECT_THROW(videos.setPlayback(video, {.volume = 1.0F, .speed = 0.0F}), core::ContractError);
    EXPECT_FLOAT_EQ(videos.getState(video).playback.volume, 0.0F);
    EXPECT_FLOAT_EQ(videos.getState(video).playback.speed, 1.0F);
}

} // namespace haylen::graphics
