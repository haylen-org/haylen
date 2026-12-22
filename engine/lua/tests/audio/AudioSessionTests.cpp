#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::audio {

class AudioSessionTest : public haylen::audio::MixerFixture {};

// A script asks for a session with an owner, hears it change and leaves its request with the connection, while a bus that leaves the session plays without holding it.
TEST_F(AudioSessionTest, ScriptsRequestTheAudioSession) {
    const std::vector<std::uint8_t> loop = test::TestFiles::wav(kRate, 1, makeSignal(48000, 1, 0.5F));
    test::LuaFixture fixture({{"haylen.json", R"({"audio": {"session": "soloAmbient"}})"}, {"content/sfx/loop.wav", std::string(loop.begin(), loop.end())}});
    fixture.runLua("audio = require('haylen.audio') heard = {} require('haylen.events').on('audioSessionChanged', function(event) heard[#heard + 1] = event.category .. ' ' .. tostring(event.record) .. ' ' .. event.yield end)");
    EXPECT_EQ(fixture.lua("local state = audio.session() return tostring(state.active) .. ' ' .. state.category .. ' ' .. tostring(state.mixWithOthers) .. ' ' .. state.yield"), "false ambient true none");

    fixture.runLua("audio.setBusSession('ui', 'leave') click = audio.play(require('haylen.assets').load('sfx/loop.wav'), {bus = 'ui', loop = true})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return audio.busSession('ui') .. ' ' .. audio.busSession('sfx') .. ' ' .. tostring(audio.session().active)"), "leave hold false");

    fixture.runLua("call = audio.addSessionRequest({category = 'playback', record = true, voice = true, yield = 'duck'})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local state = audio.session() return state.category .. ' ' .. tostring(state.record) .. ' ' .. tostring(state.voice) .. ' ' .. tostring(state.mixWithOthers) .. ' ' .. state.yield"), "playback true true false duck");

    fixture.runLua("call:disconnect()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return tostring(audio.session().active) .. ' ' .. table.concat(heard, ',')"), "false playback true duck,ambient false none");

    EXPECT_NE(fixture.lua("audio.addSessionRequest({category = 'ambient', mixWithOthers = true})").find("mixes with other apps only in the category \"playback\""), std::string::npos);
    EXPECT_NE(fixture.lua("audio.addSessionRequest({loud = true})").find("Unknown option \"loud\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.setBusSession('ui', 'keep')").find("keep"), std::string::npos);
}

} // namespace haylen::lua::audio
