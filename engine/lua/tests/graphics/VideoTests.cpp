#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Video.hpp"
#include "haylen/graphics/VideoPlugin.hpp"
#include "haylen/io/PackageReader.hpp"
#include "runtime/headless/Device.hpp"
#include "support/FakeVideoDecoder.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics {

class VideoTest : public ::testing::Test {
  protected:
    VideoTest() : fixture({{"content/videos/intro.mp4", "not a real video"}, {"content/videos/broken.mp4", "broken"}}) {
        useDecoder({});
        fixture.runLua("video = require('haylen.video') events = {}");
    }

    // Opens every video with the fake decoder of the settings, and the file `videos/broken.mp4` with an error.
    void useDecoder(test::FakeVideoDecoder::Settings settings) {
        // clang-format off
        fixture.device().setVideoOpener([settings, log = log](std::shared_ptr<haylen::io::PackageReader> file, std::string_view path) -> std::unique_ptr<haylen::platform::NativeVideoDecoder> {
            if (path == "videos/broken.mp4") {
                throw std::runtime_error("The file is no video this platform decodes.");
            }

            EXPECT_EQ(file->getSize(), 16U);
            {
                const std::scoped_lock lock(log->mutex);
                ++log->opened;
            }
            return std::make_unique<test::FakeVideoDecoder>(settings, log);
        });
        // clang-format on
    }

    // Loads the intro with the options and waits until it is ready.
    void loadIntro(const std::string& options = "{}") {
        fixture.runLua("intro = video.load('videos/intro.mp4', " + options + ") intro:on('ready', function() events[#events + 1] = 'ready' end) intro:on('complete', function() events[#events + 1] = 'complete' end)");
        ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.state") != "loading"; }));
    }

    ~VideoTest() override {
        hold(false);
    }

    // Holds every read of a frame of the decoder while the value is set, as a decoder that falls behind the playback does.
    void hold(bool value) {
        {
            const std::scoped_lock lock(log->mutex);
            log->held = value;
        }
        log->released.notify_all();
    }

    // Plays frames until the paused intro decoded its first frame and the frames it keeps ahead, after which its decoder reads nothing until the video moves, so a hold catches only the reads that come after.
    void waitForFramesAhead() {
        // clang-format off
        ASSERT_TRUE(fixture.frameUntil([this] {
            const std::scoped_lock lock(log->mutex);
            return log->framesRead == 1 + static_cast<int>(haylen::graphics::Video::kFramesAhead);
        }));
        // clang-format on
    }

    // Plays frames until the time of the video reaches the seconds.
    void playUntil(double seconds) {
        ASSERT_TRUE(fixture.frameUntil([this, seconds] { return std::stod(fixture.lua("return intro.time")) >= seconds; }));
    }

    std::shared_ptr<test::FakeVideoDecoder::Log> log = std::make_shared<test::FakeVideoDecoder::Log>();
    test::LuaFixture fixture;
};

TEST_F(VideoTest, LoadsInTheBackgroundAndShowsTheFirstFrame) {
    fixture.runLua("intro = video.load('videos/intro.mp4')");
    EXPECT_EQ(fixture.lua("return intro.state .. ' ' .. intro.width .. ' ' .. intro.duration .. ' ' .. intro.texture.width"), "loading 0 0.0 1");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.frameCount") == "1"; }));
    EXPECT_EQ(fixture.lua("return intro.state .. ' ' .. intro.width .. 'x' .. intro.height .. ' ' .. intro.duration .. ' ' .. intro.texture.width .. 'x' .. intro.texture.height"), "ready 4x2 1.0 4x2");
    EXPECT_EQ(fixture.lua("return tostring(intro.playing) .. ' ' .. tostring(intro.completed) .. ' ' .. intro.time .. ' ' .. tostring(intro.error)"), "false false 0.0 nil");

    // A paused video keeps its first frame and decodes only the few frames it keeps ahead.
    fixture.frames(10);
    EXPECT_EQ(fixture.lua("return intro.frameCount"), "1");
    const std::scoped_lock lock(log->mutex);
    EXPECT_LE(log->framesRead, 6);
}

// A phone stores an upright video of 2 by 4 pixels as turned pictures of 4 by 2.
TEST_F(VideoTest, ShowsAVideoThatItsFileStoresTurnedInItsUprightSize) {
    test::FakeVideoDecoder::Settings settings;
    settings.info.turn = haylen::platform::NativeVideoDecoder::Turn::Quarter;
    useDecoder(settings);
    loadIntro();
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.frameCount") == "1"; }));
    EXPECT_EQ(fixture.lua("return intro.width .. 'x' .. intro.height .. ' ' .. intro.texture.width .. 'x' .. intro.texture.height"), "2x4 2x4");
}

TEST_F(VideoTest, PlaysToItsEndOnceAndPlaysAgainFromTheStart) {
    loadIntro("{autoplay = true}");
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ') .. ' ' .. tostring(intro.playing)"), "ready true");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(intro.completed)") == "true"; }));
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ') .. ' ' .. tostring(intro.playing)"), "ready complete false");
    fixture.frames(10);
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ')"), "ready complete");
    EXPECT_GE(std::stoi(fixture.lua("return intro.frameCount")), 5);

    fixture.runLua("intro:play()");
    EXPECT_EQ(fixture.lua("return intro.time .. ' ' .. tostring(intro.completed)"), "0.0 false");
    playUntil(0.3);
    const std::scoped_lock lock(log->mutex);
    EXPECT_EQ(log->seeks.front(), 0.0);
}

// The clock waits at the end until the decoder delivered the last frame, so the loop comes after as many frames as the decoder needs, and the test waits for the time to go back.
TEST_F(VideoTest, LoopsWithoutEnding) {
    loadIntro("{autoplay = true, loop = true}");
    double last = 0.0;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this, &last] {
        const double now = std::stod(fixture.lua("return intro.time"));
        const bool wrapped = now < last;
        last = now;
        return wrapped;
    }));
    ASSERT_TRUE(fixture.frameUntil([this] {
        const std::scoped_lock lock(log->mutex);
        return !log->seeks.empty() && log->seeks.back() == 0.0;
    }));
    // clang-format on
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ') .. ' ' .. tostring(intro.playing)"), "ready true");
}

TEST_F(VideoTest, SeeksPausesAndPlaysAtItsRate) {
    loadIntro();
    fixture.runLua("intro.time = 0.55");
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this] {
        const std::scoped_lock lock(log->mutex);
        return !log->seeks.empty();
    }));
    // clang-format on
    EXPECT_EQ(fixture.lua("return intro.time"), "0.55");
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_DOUBLE_EQ(log->seeks.back(), 0.55);
    }

    // The decoder falls behind while the video plays at twice its speed, so the clock stops at the end and waits for the last frame there.
    hold(true);
    fixture.runLua("intro.rate = 2 intro:play()");
    fixture.frames(8, 0.05);
    EXPECT_EQ(fixture.lua("return intro.time .. ' ' .. tostring(intro.playing) .. ' ' .. tostring(intro.completed)"), "1.0 true false");
    hold(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(intro.completed)") == "true"; }));
    EXPECT_EQ(fixture.lua("return intro.time .. ' ' .. tostring(intro.playing)"), "1.0 false");
    fixture.runLua("intro:seek(0.1) intro:pause()");
    fixture.frames(5, 0.05);
    EXPECT_EQ(fixture.lua("return intro.time .. ' ' .. tostring(intro.playing)"), "0.1 false");
    EXPECT_NE(fixture.lua("intro.rate = 8").find("The rate of a video must be from 0.25 to 4."), std::string::npos);
    EXPECT_NE(fixture.lua("intro:seek(0 / 0)").find("A video seeks to a finite number of seconds."), std::string::npos);
    EXPECT_NE(fixture.lua("intro.volume = -1").find("The volume of a video must be zero or positive."), std::string::npos);
}

// A paused video shows the time that another clock gives it: small steps ahead take the frames that decode anyway, a jump seeks, a jump that comes meanwhile waits for the picture of the one before, and a video that loops wraps the time around its end.
TEST_F(VideoTest, FollowsTheTimeOfTheApp) {
    loadIntro();
    waitForFramesAhead();
    fixture.runLua("intro:follow(0.2)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.frameCount") == "2"; }));
    EXPECT_EQ(fixture.lua("return intro.time .. ' ' .. tostring(intro.playing) .. ' ' .. tostring(intro.seeking)"), "0.2 false false");
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_TRUE(log->seeks.empty());
    }

    hold(true);
    fixture.runLua("intro:follow(0.1) intro:follow(0.5)");
    fixture.frames(3);
    EXPECT_EQ(fixture.lua("return tostring(intro.seeking)"), "true");
    hold(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(intro.seeking)") == "false"; }));
    EXPECT_EQ(fixture.lua("return intro.time"), "0.5");
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_EQ(log->seeks, std::vector<double>{0.1});
    }

    fixture.runLua("intro.loop = true intro:follow(1.25)");
    EXPECT_EQ(fixture.lua("return intro.time"), "0.25");
    EXPECT_NE(fixture.lua("intro:follow(1 / 0)").find("A video follows a finite number of seconds."), std::string::npos);
}

TEST_F(VideoTest, HoldsWithThePauseOfTheGameByItsProcessMode) {
    loadIntro("{autoplay = true}");
    fixture.runLua("always = video.load('videos/intro.mp4', {autoplay = true, processMode = 'always'})");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return always.state") == "ready"; }));
    fixture.engine().setPaused(true);
    const std::string held = fixture.lua("return intro.time");
    EXPECT_TRUE(fixture.frameUntil([this] { return std::stod(fixture.lua("return always.time")) > 0.2; }));
    EXPECT_EQ(fixture.lua("return intro.time"), held);
}

TEST_F(VideoTest, PlaysItsSoundThroughABusOfTheMixer) {
    haylen::audio::Mixer& mixer = fixture.engine().getService<haylen::audio::Audio>().getMixer();
    const std::size_t before = mixer.getVoiceCount();
    loadIntro("{bus = 'music', volume = 0.5}");
    EXPECT_EQ(mixer.getVoiceCount(), before);
    fixture.runLua("intro:play()");
    fixture.frames(1);
    EXPECT_EQ(mixer.getVoiceCount(), before + 1);
    fixture.runLua("intro.muted = true intro.volume = 0.25");
    EXPECT_EQ(fixture.lua("return tostring(intro.muted) .. ' ' .. intro.volume"), "true 0.25");

    // A seek starts the sound of the new time on a voice of its own, and the release stops it.
    fixture.runLua("intro:seek(0.5)");
    fixture.frames(1);
    EXPECT_EQ(mixer.getVoiceCount(), before + 1);
    fixture.runLua("intro:release()");
    fixture.frames(1);
    EXPECT_EQ(mixer.getVoiceCount(), before);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics::VideoPlugin>().getVideoCount(), 0U);

    // A released video never plays again, and a bus that does not exist is refused when the video loads.
    EXPECT_NE(fixture.lua("intro:play()").find("The video was released, so it no longer plays."), std::string::npos);
    EXPECT_EQ(mixer.getVoiceCount(), before);
    EXPECT_NE(fixture.lua("video.load('videos/intro.mp4', {bus = 'missing'})").find("The video plays its sound through the audio bus \"missing\", which does not exist."), std::string::npos);
}

// An app that leaves out the audio still shows its videos, which play as files without a sound track.
TEST_F(VideoTest, PlaysWithoutTheAudioOfTheEngineAsAFileWithoutASoundTrack) {
    test::LuaFixture silent({{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.audio"]}})"}, {"content/videos/sign.mp4", "not a real video"}});
    // clang-format off
    silent.device().setVideoOpener([log = log](std::shared_ptr<haylen::io::PackageReader>, std::string_view) -> std::unique_ptr<haylen::platform::NativeVideoDecoder> {
        return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
    });
    // clang-format on
    silent.runLua("sign = require('haylen.video').load('videos/sign.mp4', {bus = 'missing', autoplay = true, volume = 0.5}) sign:on('complete', function() ended = true end)");
    ASSERT_TRUE(silent.frameUntil([&silent] { return std::stod(silent.lua("return sign.time")) > 0.0; }));
    const double before = std::stod(silent.lua("return sign.time"));
    silent.frames(6);
    EXPECT_NEAR(std::stod(silent.lua("return sign.time")) - before, 6.0 / 60.0, 0.001);
    ASSERT_TRUE(silent.frameUntil([&silent] { return silent.lua("return tostring(ended)") == "true"; }));
    const std::scoped_lock lock(log->mutex);
    EXPECT_EQ(log->soundTime, 0.0);
}

// A seek while the decoder reads the end of the sound for the time it leaves plays the sound of the new time.
TEST_F(VideoTest, PlaysTheSoundOfASeekThatLandsWhileTheEndOfTheSoundDecodes) {
    loadIntro();
    waitForFramesAhead();
    hold(true);
    fixture.runLua("intro:seek(0.9)");
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this] {
        const std::scoped_lock lock(log->mutex);
        return !log->seeks.empty() && log->seeks.back() == 0.9;
    }));
    // clang-format on

    // The read of the frame at 0.9 waits while the video seeks back to the start, and then decodes the sound up to the end.
    fixture.runLua("intro:seek(0)");
    hold(false);
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this] {
        const std::scoped_lock lock(log->mutex);
        return log->seeks.back() == 0.0 && log->soundTime > 0.0 && log->soundTime < 0.9;
    }));
    // clang-format on
}

// The recording of a still screen holds one picture for seconds, while its sound goes on.
TEST_F(VideoTest, DecodesItsSoundThroughAPictureThatShowsForSeconds) {
    useDecoder({.info = {.duration = 8.0, .width = 4, .height = 2, .sampleRate = 8000, .channels = 2}, .frameRate = 0.25});
    loadIntro("{autoplay = true}");
    playUntil(1.0);
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_GT(log->soundTime, 1.0);
        EXPECT_LT(log->soundTime, 2.0);
    }

    playUntil(3.0);
    const std::scoped_lock lock(log->mutex);
    EXPECT_GT(log->soundTime, 3.0);
    EXPECT_LT(log->soundTime, 4.0);
}

// A frame that takes long moves the clock of the frames by a bounded step, while the output plays on, so the picture goes to where the sound is and never back.
TEST_F(VideoTest, KeepsThePictureWithItsSoundThroughAFrameThatTakesLong) {
    useDecoder({.info = {.duration = 4.0, .width = 4, .height = 2, .sampleRate = 8000, .channels = 2}});
    loadIntro("{autoplay = true}");
    playUntil(1.0);

    // A paused video decodes the sound ahead of its time, so the output finds what it plays through the long frame.
    fixture.runLua("intro:pause()");
    const double before = std::stod(fixture.lua("return intro.time"));
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this, before] {
        const std::scoped_lock lock(log->mutex);
        return log->soundTime >= before + 0.24;
    }));
    // clang-format on
    fixture.runLua("intro:play()");
    fixture.frames(1);
    fixture.engine().getService<haylen::audio::Audio>().getMixer().update(0.2F);
    fixture.frames(1);
    double last = std::stod(fixture.lua("return intro.time"));
    EXPECT_GT(last, before + 0.14);
    EXPECT_LT(last, before + 0.3);

    for (int frame = 0; frame < 30; ++frame) {
        fixture.frames(1);
        const double now = std::stod(fixture.lua("return intro.time"));
        EXPECT_GE(now, last);
        last = now;
    }

    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(intro.completed)") == "true"; }));
    EXPECT_EQ(fixture.lua("return intro.time"), "4.0");
}

TEST_F(VideoTest, ReportsFilesThatFailAndPlatformsWithoutADecoder) {
    fixture.runLua("broken = video.load('videos/broken.mp4') broken:on('error', function(error) events[#events + 1] = error.code .. ': ' .. error.message end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return broken.state") == "failed"; }));
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ')"), "failed: The file is no video this platform decodes.");
    EXPECT_EQ(fixture.lua("return broken.error"), "The file is no video this platform decodes.");
    EXPECT_NE(fixture.lua("video.load('videos/missing.mp4')").find("content/videos/missing.mp4\" was not found."), std::string::npos);
    EXPECT_NE(fixture.lua("video.load('videos/intro.mp4', {speed = 2})").find("Unknown option \"speed\"."), std::string::npos);
    EXPECT_NE(fixture.lua("broken:on('paused', function() end)").find("The video has no event \"paused\". Its events are \"ready\", \"complete\" and \"error\"."), std::string::npos);

    // A decoder that breaks while the video plays fails it with its message.
    useDecoder({.failAt = 3});
    loadIntro("{autoplay = true}");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.state") == "failed"; }));
    EXPECT_EQ(fixture.lua("return intro.error"), "The fake video broke at its frame 3.");

    fixture.device().setVideoOpener({});
    fixture.runLua("events = {} none = video.load('videos/intro.mp4') none:on('error', function(error) events[#events + 1] = error.code end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return none.state") == "failed"; }));
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ') .. ' ' .. none.error"), "unsupported This platform has no decoder of video files.");
}

// A size that the device cannot hold fails the video with the sentence of its size, whether the decoder tells it when it opens or a frame brings it later.
TEST_F(VideoTest, FailsAVideoLargerThanTheDeviceHolds) {
    useDecoder({.info = {.duration = 1.0, .width = 20000, .height = 2}});
    fixture.runLua("events = {} wide = video.load('videos/intro.mp4') wide:on('error', function(error) events[#events + 1] = error.message end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return wide.state") == "failed"; }));
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ')"), "The video is 20000 by 2 pixels, larger than the 16384 pixels that a texture of this GPU holds on each side.");

    useDecoder({.frameWidth = 20000});
    fixture.runLua("events = {} grown = video.load('videos/intro.mp4', {autoplay = true}) grown:on('error', function(error) events[#events + 1] = error.message end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return grown.state") == "failed"; }));
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ') .. ' ' .. grown.texture.width"), "The video is 20000 by 2 pixels, larger than the 16384 pixels that a texture of this GPU holds on each side. 4");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A video seeks before it knows its duration, and one that closed while the frame walks the videos does nothing more.
TEST_F(VideoTest, SeeksWhileItLoadsAndStopsOnceClosed) {
    fixture.runLua("intro = video.load('videos/intro.mp4') intro.time = -1");
    EXPECT_EQ(fixture.lua("return intro.time"), "0.0");

    haylen::graphics::VideoPlugin& plugin = fixture.engine().getService<haylen::graphics::VideoPlugin>();
    const std::shared_ptr<haylen::graphics::Video> closed = plugin.create(fixture.engine(), std::string_view("videos/intro.mp4"), {});
    int readies = 0;
    const haylen::core::Connection connection = closed->ready.connect([&readies] { ++readies; });
    closed->close();
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.state") == "ready"; }));
    fixture.frames(5);
    EXPECT_EQ(readies, 0);
    EXPECT_EQ(closed->getWidth(), 0);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A file that changes opens its videos again at the time they show, playing or paused as they were, without announcing again that they are ready.
TEST_F(VideoTest, OpensItsVideosAgainWhereTheyWereOnceTheFileChanges) {
    loadIntro("{autoplay = true}");
    fixture.runLua("paused = video.load('videos/intro.mp4') paused.time = 0.5");
    playUntil(0.2);
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return paused.state") == "ready"; }));
    const double played = std::stod(fixture.lua("return intro.time"));
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_EQ(log->opened, 2);
    }

    const haylen::assets::Manager::Reload reloaded = fixture.engine().getAssets().reload("videos/intro.mp4");
    EXPECT_EQ(reloaded.inPlace, 1U);
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this] {
        const std::scoped_lock lock(log->mutex);
        return log->opened == 4;
    }));
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.state .. ' ' .. paused.state") == "ready ready"; }));
    EXPECT_GE(std::stod(fixture.lua("return intro.time")), played);
    EXPECT_EQ(fixture.lua("return tostring(intro.playing) .. ' ' .. tostring(paused.playing) .. ' ' .. paused.time"), "true false 0.5");
    EXPECT_EQ(fixture.lua("return table.concat(events, ' ') .. ' ' .. paused.file.path .. ' ' .. tostring(intro.file == paused.file)"), "ready videos/intro.mp4 true");
    playUntil(played + 0.1);
}

// A video of a file that another load handed out opens that file, and an asynchronous load of a file that is missing fails the video with the reason of the asset.
TEST_F(VideoTest, PlaysTheFileOfAnAssetAndFailsAFileThatDoesNotLoad) {
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        async = require('async')
        file = assets.load('videos/intro.mp4')
        clip = video.load(file)
        async.spawn(function()
            local loaded, failure = video.loadAsync('videos/missing.mp4'):await()
            events[#events + 1] = tostring(loaded) .. ' ' .. failure
        end)
    )");
    // clang-format on
    EXPECT_EQ(fixture.lua("return file.path .. ' ' .. tostring(clip.file == file)"), "videos/intro.mp4 true");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return clip.state .. ' ' .. #events") == "ready 1"; }));
    EXPECT_NE(fixture.lua("return events[1]").find("nil The package file"), std::string::npos);
    EXPECT_NE(fixture.lua("return events[1]").find("content/videos/missing.mp4\" was not found."), std::string::npos);
}

// A video made from bytes plays the bytes that the app held, under the name of a file of the package that holds others.
TEST_F(VideoTest, PlaysTheBytesThatTheAppHoldsInPlaceOfTheFileOfTheirName) {
    std::string read;
    // clang-format off
    fixture.device().setVideoOpener([log = log, &read](std::shared_ptr<haylen::io::PackageReader> file, std::string_view) -> std::unique_ptr<haylen::platform::NativeVideoDecoder> {
        std::vector<std::uint8_t> bytes(static_cast<std::size_t>(file->getSize()));
        file->readExactly(0, bytes);
        {
            const std::scoped_lock lock(log->mutex);
            read.assign(bytes.begin(), bytes.end());
        }
        return std::make_unique<test::FakeVideoDecoder>(test::FakeVideoDecoder::Settings{}, log);
    });
    fixture.runLua(R"(
        assets = require('haylen.assets')
        clip = video.load(assets.decode('videos/intro.mp4', 'a downloaded video'), {autoplay = true})
        clip:on('complete', function() events[#events + 1] = 'complete' end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return #events") == "1"; }));
    EXPECT_EQ(fixture.lua("return clip.width .. ' ' .. clip.file.path .. ' ' .. assets.cachedCount()"), "4 videos/intro.mp4 0");
    const std::scoped_lock lock(log->mutex);
    EXPECT_EQ(read, "a downloaded video");
}

TEST_F(VideoTest, ResolvesAnAsynchronousLoadOnceReadyAndEndsWithItsOwner) {
    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        owner = {}
        async.spawn(function()
            local loaded = video.loadAsync('videos/intro.mp4', {owner = owner}):await()
            events[#events + 1] = loaded.state .. ' ' .. loaded.width
        end)
        async.spawn(function()
            local loaded, failure = video.loadAsync('videos/broken.mp4'):await()
            events[#events + 1] = tostring(loaded) .. ' ' .. failure
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return #events") == "2"; }));
    EXPECT_EQ(fixture.lua("table.sort(events) return table.concat(events, ', ')"), "nil The file is no video this platform decodes., ready 4");
    haylen::graphics::VideoPlugin& plugin = fixture.engine().getService<haylen::graphics::VideoPlugin>();
    EXPECT_EQ(plugin.getVideoCount(), 2U);
    fixture.runLua("owner = nil collectgarbage() collectgarbage()");
    fixture.frames(2);
    EXPECT_EQ(plugin.getVideoCount(), 1U);
}

// A load that its owner or its cancellation gives up releases its video and rejects as cancelled without stopping the app.
TEST_F(VideoTest, TheOwnerOrTheCancellationGivesUpAnAsynchronousLoad) {
    // clang-format off
    fixture.runLua(R"(
        async, haylen = require('async'), require('haylen')
        failures = {}
        function watch(name, promise)
            async.spawn(function()
                local _, message, failure = promise:await()
                failures[name] = failure and (failure.code .. ' ' .. message) or 'settled'
            end)
        end
        owner, cancellation = {}, haylen.newCancellation()
        watch('owned', video.loadAsync('videos/intro.mp4', {owner = owner}))
        watch('cancelled', video.loadAsync('videos/intro.mp4', {cancel = cancellation}))
        owner = nil
        collectgarbage()
        cancellation:cancel()
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return failures.owned ~= nil and failures.cancelled ~= nil") == "true"; }));
    const std::string cancelled = "cancelled The call \"video.loadAsync\" was cancelled.";
    EXPECT_EQ(fixture.lua("return failures.owned"), cancelled);
    EXPECT_EQ(fixture.lua("return failures.cancelled"), cancelled);
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics::VideoPlugin>().getVideoCount(), 0U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_NE(fixture.lua("video.loadAsync('videos/intro.mp4', {timeout = 2})").find("Unknown option \"timeout\"."), std::string::npos);
}

TEST_F(VideoTest, FollowsADecoderWithAClockOfItsOwn) {
    useDecoder({.info = {.duration = 2.0, .width = 8, .height = 4, .sampleRate = 8000, .channels = 1, .clocked = true}});

    // The video waits for the size that the decoder learns after it opens, and fails with the error a read reports meanwhile.
    {
        const std::scoped_lock lock(log->mutex);
        log->sized = false;
    }
    fixture.runLua("intro = video.load('videos/intro.mp4')");
    fixture.frames(5);
    EXPECT_EQ(fixture.lua("return intro.state"), "loading");
    {
        const std::scoped_lock lock(log->mutex);
        log->error = "The browser could not play the video.";
    }
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return intro.state") == "failed"; }));
    EXPECT_EQ(fixture.lua("return intro.error"), "The browser could not play the video.");
    {
        const std::scoped_lock lock(log->mutex);
        log->sized = true;
        log->error.clear();
    }
    loadIntro();
    fixture.runLua("intro.rate = 1.5 intro:play()");
    fixture.frames(1);
    {
        const std::scoped_lock lock(log->mutex);
        EXPECT_EQ(log->controls.back(), "play 1.5");
        log->clock = 0.75;
        log->frameShown = true;
    }
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return intro.time .. ' ' .. intro.frameCount .. ' ' .. intro.texture.width"), "0.75 1 8");
    fixture.runLua("intro:seek(1.25) intro:pause()");
    fixture.frames(1);
    const std::scoped_lock lock(log->mutex);
    EXPECT_DOUBLE_EQ(log->seeks.back(), 1.25);
    EXPECT_EQ(log->controls.back(), "pause");

    // The frame thread alone reads a decoder with a clock of its own.
    EXPECT_EQ(log->readingThreads, std::set{std::this_thread::get_id()});
}

} // namespace haylen::lua::graphics
