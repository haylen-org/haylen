#include <gtest/gtest.h>

#include <chrono>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "audio/AudioOutputFixture.hpp"
#include "audio/Device.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/platform/Event.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::audio {

class AudioOutputTest : public haylen::audio::AudioOutputFixture {};

TEST_F(AudioOutputTest, PlaysInTheBackgroundOnlyForAnAppThatDeclaresIt) {
    accepting = true;
    test::LuaFixture fixture({{"haylen.json", R"({"name": "Night Radio", "identifier": "com.haylen.app.radio", "audio": {"session": "playback"}})"}}, nullptr, {.audioOutput = testOutput});
    EXPECT_TRUE(fixture.device().isBackgroundAudio());
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return !fixture.engine().getService<haylen::audio::Audio>().getMixer().isOutputOpening(); }));
    haylen::audio::Mixer& radio = fixture.engine().getService<haylen::audio::Audio>().getMixer();

    // In the background the output runs only while a voice plays, so the system may suspend an app whose sound ended, and a voice that starts there brings the output back.
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    fixture.frames(1);
    EXPECT_EQ(radio.getOutputState(), haylen::audio::Mixer::OutputState::Suspended);
    radio.play(makeTone(toFrames(5.0F)));
    fixture.frames(1);
    EXPECT_EQ(radio.getOutputState(), haylen::audio::Mixer::OutputState::Running);

    // The app turns it off and on again while it runs, and the output follows at once.
    fixture.runLua("audio = require('haylen.audio')");
    EXPECT_EQ(fixture.lua("return audio.background()"), "true");
    fixture.runLua("audio.setBackground(false)");
    EXPECT_EQ(radio.getOutputState(), haylen::audio::Mixer::OutputState::Suspended);
    EXPECT_FALSE(fixture.device().isBackgroundAudio());
    fixture.runLua("audio.setBackground(true)");
    fixture.frames(1);
    EXPECT_EQ(radio.getOutputState(), haylen::audio::Mixer::OutputState::Running);
    EXPECT_TRUE(fixture.device().isBackgroundAudio());
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Resumed});
    fixture.frames(1);
    EXPECT_EQ(radio.getOutputState(), haylen::audio::Mixer::OutputState::Running);

    // An app that does not declare it to the system stops its output in the background whatever plays.
    const std::string_view game = R"({"name": "Haylen Island", "identifier": "com.haylen.app.island"})";
    fixture.package().setFile("haylen.json", std::vector<std::uint8_t>(game.begin(), game.end()));
    fixture.device().setBackgroundAudioDeclared(false);
    fixture.restart();
    EXPECT_FALSE(fixture.device().isBackgroundAudio());
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return !fixture.engine().getService<haylen::audio::Audio>().getMixer().isOutputOpening(); }));
    haylen::audio::Mixer& island = fixture.engine().getService<haylen::audio::Audio>().getMixer();
    island.play(makeTone(toFrames(5.0F)));
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    fixture.frames(1);
    EXPECT_EQ(island.getOutputState(), haylen::audio::Mixer::OutputState::Suspended);
    EXPECT_NE(fixture.lua("require('haylen.audio').setBackground(true)").find(R"(The app plays in the background only when it declares that to the system, with the mode "audio" of "UIBackgroundModes" in its "Info.plist" on Apple platforms and a service of the type "mediaPlayback" in its manifest on Android, which a plugin that plays in the background brings.)"), std::string::npos);
}

// A script that awaits a track while its app plays in the background goes on there, halted as the app is.
TEST_F(AudioOutputTest, ATrackLoadsAndPlaysInTheBackground) {
    accepting = true;
    const std::string track = test::TestFiles::toText(test::TestFiles::wav(48000, 1, std::vector<float>(48000, 0.25F)));
    test::LuaFixture fixture({{"content/music/road.wav", track}, {"content/images/cover.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0x99FF3366))}}, nullptr, {.audioOutput = testOutput});
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return !fixture.engine().getService<haylen::audio::Audio>().getMixer().isOutputOpening(); }));
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::Suspended});
    fixture.frames(1);
    // clang-format off
    fixture.runLua(R"(
        local assets, audio = require('haylen.assets'), require('haylen.audio')
        halted = require('haylen').halted()
        require('async').spawn(function()
            cover = assets.loadAsync('images/cover.png'):await()
            voice = audio.playMusic(assets.loadAsync('music/road.wav', 'sound', {stream = true}):await())
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return voice ~= nil") == "true"; }, std::chrono::seconds(20)));
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return tostring(halted) .. ' ' .. cover.width .. ' ' .. tostring(voice.active)"), "true 8 true");
    EXPECT_EQ(fixture.engine().getService<haylen::audio::Audio>().getMixer().getOutputState(), haylen::audio::Mixer::OutputState::Running);
}

TEST_F(AudioOutputTest, PublishesTheUnlockOfTheOutput) {
    accepting = true;
    locked = true;
    test::LuaFixture fixture({}, nullptr, {.audioOutput = testOutput});
    fixture.runLua("audio = require('haylen.audio') unlocked = 0 require('haylen.events').on('audioUnlocked', function() unlocked = unlocked + 1 end)");
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return !fixture.engine().getService<haylen::audio::Audio>().getMixer().isOutputOpening(); }));
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return audio.outputState() .. ' ' .. unlocked"), "locked 0");
    locked = false;
    fixture.frames(2);
    EXPECT_EQ(fixture.lua("return audio.outputState() .. ' ' .. unlocked .. ' ' .. tostring(audio.outputLatency() > 0)"), "running 1 true");
}

TEST_F(AudioOutputTest, RunsAnAppWhoseOutputDoesNotAnswer) {
    accepting = true;
    hang();
    test::LuaFixture fixture({{"source/main.lua", "frames = 0 require('haylen.scene').push({update = function() frames = frames + 1 end})"}}, nullptr, {.audioOutput = testOutput});
    EXPECT_EQ(fixture.lua("return require('haylen.audio').hasDevice()"), "true");
    EXPECT_EQ(fixture.lua("return require('haylen.audio').outputOpening()"), "true");

    // The app updates and draws its frames while the system keeps the device waiting, and plays sound once it answers.
    fixture.frames(240);
    EXPECT_EQ(fixture.lua("return frames"), "240");
    EXPECT_EQ(fixture.lua("return require('haylen.audio').outputAvailable()"), "false");
    EXPECT_EQ(getWarnings().size(), 1U);
    answer();
    EXPECT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return require('haylen.audio').outputAvailable()") == "true"; }));
    EXPECT_EQ(fixture.lua("return require('haylen.audio').outputOpening()"), "false");
}

TEST_F(AudioOutputTest, OpensTheOutputAgainWhenTheSystemResetsItsServices) {
    accepting = true;
    test::LuaFixture fixture({}, nullptr, {.audioOutput = testOutput});
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return require('haylen.audio').outputAvailable()") == "true"; }));
    const int closed = closedDevices;

    // The new output opens once the one before it closed, so an output that is available tells that the old one is gone.
    fixture.engine().handleEvent({.type = haylen::platform::Event::Type::AudioServicesReset});
    EXPECT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return require('haylen.audio').outputAvailable()") == "true"; }));
    EXPECT_EQ(closedDevices, closed + 1);

    fixture.runLua("require('haylen.audio').restartOutput()");
    EXPECT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return require('haylen.audio').outputAvailable()") == "true"; }));
    EXPECT_EQ(closedDevices, closed + 2);
}

} // namespace haylen::lua::audio
