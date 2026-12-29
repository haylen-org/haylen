#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "support/ContentServer.hpp"
#include "support/LuaFixture.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::lua::audio {

// Opens sounds of a local server from Lua, whose voices play while the bytes travel.
class RemoteSoundTest : public haylen::audio::MixerFixture {
  protected:
    void SetUp() override {
        const std::vector<std::uint8_t> positions = makePositions(std::uint64_t{kRate} * 4);
        served.write("music/positions.wav", std::string(positions.begin(), positions.end()));
        fixture.runLua("audio = require('haylen.audio') async = require('async') address = '" + server.getUrl() + "'");
    }

    test::TemporaryDirectory served;
    test::ContentServer server{served.getPath()};
    test::LuaFixture fixture;
};

// The voice waits while the bytes it reads next travel, and the app hears it wait and play again.
TEST_F(RemoteSoundTest, OpensASoundOfTheNetworkAndHearsItsVoiceBuffer) {
    server.setDelay(200);
    // clang-format off
    fixture.runLua(R"(
        heard = {}
        require('haylen.events').on('audioBuffering', function(event)
            heard[#heard + 1] = tostring(event.buffering) .. (event.voice == voice and ' voice' or '')
        end)
        async.spawn(function()
            sound = audio.openStreamAsync(address .. 'music/positions.wav', {readAhead = 1}):await()
            voice = audio.play(sound)
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(heard[2] ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return heard[1] .. ', ' .. heard[2]"), "true voice, false voice");
    EXPECT_EQ(fixture.lua("return sound.frameCount .. ' ' .. tostring(sound.streamed) .. ' ' .. tostring(sound.seekable)"), "192000 true true");
}

// A live source tells no length, so its voice plays forward only.
TEST_F(RemoteSoundTest, OpensALiveSourceThatPlaysOnlyForward) {
    server.setLive(true);
    fixture.runLua("async.spawn(function() sound = audio.openStreamAsync(address .. 'music/positions.wav'):await() voice = audio.play(sound) end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(voice ~= nil)") == "true"; }));

    EXPECT_EQ(fixture.lua("return tostring(sound.seekable) .. ' ' .. sound.frameCount .. ' ' .. tostring(voice.active)"), "false 0 true");
    EXPECT_NE(fixture.lua("voice.time = 1").find("The voice of a live sound cannot move to another time, since its source plays only forward."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.play(sound, {startAt = 1})").find("A live sound plays from where its source is, so its voice takes no start time and no loop region."), std::string::npos);
}

TEST_F(RemoteSoundTest, RejectsAFileThatTheServerRefuses) {
    server.setStatus("music/positions.wav", 404);
    fixture.runLua("async.spawn(function() local _, message, failure = audio.openStreamAsync(address .. 'music/positions.wav'):await() refused = failure.code .. ': ' .. message end)");
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.lua("return tostring(refused ~= nil)") == "true"; }));
    EXPECT_NE(fixture.lua("return refused").find("status 404"), std::string::npos);
}

TEST_F(RemoteSoundTest, RefusesOptionsOutOfTheirBounds) {
    EXPECT_NE(fixture.lua("audio.openStreamAsync(address, {cacheSize = 0.5})").find("The \"cacheSize\" of a remote sound must be a whole number of bytes."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openStreamAsync(address, {readAhead = 0})").find("The \"readAhead\" of a remote sound must be a finite number of seconds above 0."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openStreamAsync(address, {timeout = -1})").find("The \"timeout\" of a remote sound must be a number of seconds above 0 and up to a day."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openStreamAsync(address, {size = 2})").find("Unknown option \"size\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.openStreamAsync('ftp://example.com/song.ogg')").find("The address \"ftp://example.com/song.ogg\" is no \"http\" or \"https\" address."), std::string::npos);
}

} // namespace haylen::lua::audio
