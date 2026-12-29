#include <gtest/gtest.h>

#include <lua.hpp>

#include <cstdint>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Mixer.hpp"
#include "haylen/core/Engine.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::audio {

class AudioTest : public haylen::audio::MixerFixture {};

TEST_F(AudioTest, StreamsASoundOfTheStorageByItsAddress) {
    const std::vector<std::uint8_t> talk = test::TestFiles::wav(kRate, 2, makeSignal(48000, 2, 0.25F));
    test::LuaFixture fixture({{"content/talk.wav", std::string(talk.begin(), talk.end())}});
    // clang-format off
    fixture.runLua(R"(
        assets = require('haylen.assets')
        storage = require('haylen.storage')
        storage.writeText('podcasts/12.wav', assets.bytes('talk.wav'))
        require('async').spawn(function() episode = assets.loadAsync('storage://podcasts/12.wav', 'sound', {stream = true}):await() end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return episode ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return tostring(episode.streamed) .. ' ' .. episode.frameCount"), "true 48000");
    EXPECT_EQ(fixture.lua("return table.concat(assets.list('storage://podcasts'), ',')"), "storage://podcasts/12.wav");
    EXPECT_NE(fixture.lua("assets.load('storage://../12.wav', 'sound')").find("leaves the storage of the app"), std::string::npos);
}

TEST_F(AudioTest, PlaysSoundsFromLua) {
    const std::vector<std::uint8_t> hit = test::TestFiles::wav(kRate, 1, makeSignal(4800, 1, 0.5F));
    const std::vector<std::uint8_t> theme = test::TestFiles::wav(kRate, 2, makeSignal(48000, 2, 0.25F));
    test::LuaFixture fixture({{"content/sfx/hit.wav", std::string(hit.begin(), hit.end())}, {"content/music/theme.wav", std::string(theme.begin(), theme.end())}});
    fixture.runLua("audio = require('haylen.audio') assets = require('haylen.assets') m = require('haylen.math') hit = assets.load('sfx/hit.wav') theme = assets.load('music/theme.wav', nil, {stream = true})");

    EXPECT_EQ(fixture.lua("return hit.channels .. ' ' .. hit.sampleRate .. ' ' .. hit.frameCount .. ' ' .. tostring(hit.streamed) .. ' ' .. tostring(math.abs(hit.duration - 0.1) < 1e-6)"), "1 48000 4800 false true");
    EXPECT_EQ(fixture.lua("return theme.streamed and theme == assets.load('music/theme.wav', 'sound', {stream = true}) and theme ~= hit"), "true");
    EXPECT_EQ(fixture.lua("return audio.sampleRate() .. ' ' .. audio.channels() .. ' ' .. tostring(audio.hasDevice()) .. ' ' .. tostring(audio.outputAvailable())"), "48000 2 false false");

    // clang-format off
    const std::string varied = fixture.lua(R"(
        local function pitches()
            audio.seedVariation(7)
            local list = {}
            for index = 1, 3 do
                local voice = audio.play(hit, {pitch = 1, pitchVariation = 0.3})
                list[index] = voice.pitch
                voice:stop()
            end
            return table.concat(list, ',')
        end
        local first = pitches()
        return tostring(first == pitches()) .. ' ' .. tostring(first ~= '1.0,1.0,1.0')
    )");
    // clang-format on
    EXPECT_EQ(varied, "true true");
    EXPECT_NE(fixture.lua("audio.seedVariation(-1)").find("expected a non-negative integer"), std::string::npos);
    fixture.frames(1);

    fixture.runLua("voice = audio.play(hit, {bus = 'ui', volume = 0.5, pitch = 1.5, pan = -0.5, loop = true, fadeIn = 0.1, startAt = 0.01, x = 10, y = 20})");
    EXPECT_EQ(fixture.lua("return voice.active and audio.voiceCount() == 1 and voice.time >= 0"), "true");
    EXPECT_EQ(fixture.lua("local at = voice.position return string.format('%.1f %.1f %.1f %s %s', voice.volume, voice.pan, at.x + at.y, math.type(voice.id), tostring(voice == voice))"), "0.5 -0.5 30.0 integer true");
    EXPECT_NE(fixture.lua("voice.position = 1").find("The position of a voice is a \"Vec2\" on the plane of a 2D scene or a \"Vec3\" in the world of a 3D scene."), std::string::npos);
    EXPECT_NE(fixture.lua("voice:stop({fade = 1})").find("Unknown option \"fade\"."), std::string::npos);
    EXPECT_EQ(fixture.lua("local varied = audio.play(hit, {pitch = 1, pitchVariation = 0.2}) local p = varied.pitch varied:stop() return tostring(p >= 0.8 and p <= 1.2) .. ' ' .. voice.pitch"), "true 1.5");
    fixture.runLua("voice:pause() voice:play() voice.volume = 1 voice.pitch = 1 voice.pan = 0 voice.position = m.vec2(0, 0)");
    fixture.runLua("voice:stop() second = audio.play(hit) audio.stopAll({fadeOut = 0.1})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("voice.volume = 0.25 voice:pause() return string.format('%s %.1f %s', tostring(voice.active), voice.volume, tostring(voice.paused))"), "false 0.0 false");

    fixture.runLua("music = audio.playMusic(theme, {volume = 0.8, fade = 0, loop = false, bus = 'music', startAt = 0.01}) music.time = 0.02 music:pause()");
    EXPECT_EQ(fixture.lua("return tostring(audio.music() == theme) .. ' ' .. tostring(music.paused) .. ' ' .. tostring(audio.playMusic(theme) == music)"), "true true true");
    fixture.runLua("audio.stopMusic({fadeOut = 0})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return audio.music()"), "nil");

    fixture.runLua("audio.addBus('steps', {parent = 'sfx'}) audio.addBus('voices') audio.setBusVolume('steps', 0.3, {fade = 0.5}) audio.setBusMuted('voices', true)");
    EXPECT_EQ(fixture.lua("return audio.busVolume('steps') > 0.29 and audio.busMuted('voices') and #audio.buses() == 7"), "true");
    fixture.runLua("audio.setListener({position = {5, 6, 0}, velocity = {1, 0, 0}}) audio.setSpatialization({space = 'plane', minDistance = 10, maxDistance = 20})");
    EXPECT_EQ(fixture.lua("local listener = audio.listener() return listener.position.x .. ',' .. listener.position.y .. ' ' .. listener.velocity.x .. ' ' .. listener.forward.z .. ' ' .. listener.up.y"), "5.0,6.0 1.0 -1.0 1.0");
    EXPECT_EQ(fixture.lua("audio.shiftOrigin(require('haylen.math').dvec3(3, 0, 0)) return audio.listener().position.x"), "2.0");
    EXPECT_NE(fixture.lua("audio.setListener({place = {0, 0, 0}})").find("Unknown option \"place\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.setListener({forward = {0, 1, 0}})").find("The listener of audio needs a finite position and velocity, and a forward and an up that are finite, not zero and not along each other."), std::string::npos);

    EXPECT_EQ(fixture.lua("audio.setLimit(hit, {voices = 2, cooldown = 0.5, steal = 'quietest'}) local limit = audio.limit(hit) return limit.voices .. ' ' .. limit.cooldown .. ' ' .. limit.steal"), "2 0.5 quietest");
    EXPECT_EQ(fixture.lua("local first = audio.play(hit, {priority = 255}) local second = audio.play(hit) return tostring(first.active) .. ' ' .. tostring(second.active)"), "true false");
    EXPECT_EQ(fixture.lua("audio.setLimit(hit, {}) return audio.limit(hit)"), "nil");
    EXPECT_NE(fixture.lua("audio.setLimit(hit, {steal = 'newest'})").find("The \"steal\" of a sound limit must be \"oldest\", \"quietest\" or \"none\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.setLimit(hit, {voice = 1})").find("Unknown option \"voice\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.setLimit(hit, {cooldown = -1})").find("The cooldown of a sound must be a finite number of seconds from 0."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.play(hit, {priority = 300})").find("The priority of a voice runs from 0 to 255."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.play(hit, {volumen = 1})").find("Unknown option \"volumen\""), std::string::npos);
    EXPECT_NE(fixture.lua("audio.playMusic(theme, {crossfade = 1})").find("Unknown option \"crossfade\""), std::string::npos);
    EXPECT_NE(fixture.lua("audio.play('hit')").find("error: "), std::string::npos);
    EXPECT_NE(fixture.lua("audio.play(hit, {bus = 'missing'})").find("The audio bus \"missing\" does not exist."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.play(hit, {pitch = 0})").find("Audio needs a finite pitch above 0."), std::string::npos);
    EXPECT_NE(fixture.lua("voice.volume = 0 / 0").find("Audio needs a finite volume."), std::string::npos);
    EXPECT_NE(fixture.lua("voice.time = 0 / 0").find("Audio needs a finite time."), std::string::npos);
    EXPECT_NE(fixture.lua("return hit.loudness").find("Sound\" has no member \"loudness\""), std::string::npos);
}

// The waveform of a sound measures on the workers and arrives as the lowest and highest sample of each column.
TEST_F(AudioTest, MeasuresTheWaveformOfASound) {
    test::LuaFixture fixture;
    // clang-format off
    fixture.runLua(R"(
        audio = require('haylen.audio')
        async = require('async')
        sound = audio.newSound(string.pack('<ffff', 0.5, -0.25, -0.75, 0.25), {format = 'float32', sampleRate = 16000, channels = 1})
        async.spawn(function()
            local waveform = sound:waveformAsync(2):await()
            result = table.concat({#waveform.low, waveform.low[1], waveform.high[1], waveform.low[2], waveform.high[2]}, ' ')
        end)
    )");
    // clang-format on

    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return tostring(result ~= nil)") == "true"; }));
    EXPECT_EQ(fixture.lua("return result"), "2 -0.25 0.5 -0.75 0.25");
    EXPECT_NE(fixture.lua("sound:waveformAsync(0)").find("A waveform takes from 1 to 65536 columns."), std::string::npos);
    EXPECT_NE(fixture.lua("sound:waveformAsync(8, {size = 2})").find("Unknown option \"size\""), std::string::npos);
}

// The bytes of a sound file or of raw samples, such as the audio a plugin returns, become a sound.
TEST_F(AudioTest, MakesSoundsFromBytes) {
    test::LuaFixture fixture;
    const std::vector<std::uint8_t> wav = test::TestFiles::wav(22050, 2, makeSignal(2205, 2, 0.25F));
    lua_pushlstring(fixture.lua(), reinterpret_cast<const char*>(wav.data()), wav.size());
    lua_setglobal(fixture.lua(), "wav");
    fixture.runLua("audio = require('haylen.audio')");

    EXPECT_EQ(fixture.lua("local s = audio.newSound(wav) return s.channels .. ' ' .. s.sampleRate .. ' ' .. s.frameCount .. ' ' .. tostring(s.streamed)"), "2 22050 2205 false");
    EXPECT_EQ(fixture.lua("return tostring(audio.newSound(wav, {stream = true}).streamed)"), "true");
    EXPECT_EQ(fixture.lua("local s = audio.newSound(string.pack('<ffff', 0.5, -0.5, 0.25, 0), {format = 'float32', sampleRate = 16000, channels = 2}) return s.frameCount .. ' ' .. s.sampleRate"), "2 16000");
    EXPECT_EQ(fixture.lua("local s = audio.newSound(string.pack('<hhh', 1, 2, 3), {format = 'int16', sampleRate = 8000, channels = 1}) return s.frameCount .. ' ' .. tostring(audio.play(s).active)"), "3 true");

    EXPECT_NE(fixture.lua("audio.newSound('not audio')").find("Audio data is not a file of a sound format that the engine or a plugin decodes"), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newSound('abc', {format = 'int16', sampleRate = 8000, channels = 1})").find("Samples of this format take 2 bytes each, which 3 bytes do not fill."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newSound('abcd', {format = 'int8', sampleRate = 8000, channels = 1})").find("unknown value 'int8'"), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newSound('abcd', {format = 'int16'})").find("Raw audio needs a sample rate and channels."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newSound(wav, {sampleRate = 8000})").find("Only raw samples take a sample rate and channels"), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newSound('abcd', {format = 'int16', sampleRate = 8000, channels = 1, stream = true})").find("cannot stream"), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newSound(wav, {loop = true})").find("Unknown option \"loop\""), std::string::npos);
}

// A sound of a 3D node that begins while the system holds the audio plays unheard and ends in its time, and one whose node goes away stops.
TEST_F(AudioTest, SoundsOfNodesPlayUnheardDuringAnInterruption) {
    const std::vector<std::uint8_t> tone = test::TestFiles::wav(kRate, 1, makeSignal(4800, 1, 0.5F));
    test::LuaFixture fixture({{"content/audio/tone.wav", std::string(tone.begin(), tone.end())}});
    haylen::audio::Mixer& sound = fixture.engine().getService<haylen::audio::Audio>().getMixer();
    fixture.runLua("audio = require('haylen.audio') nodes3d = require('haylen.nodes3d') m = require('haylen.math') world = require('haylen.nodes').newWorld() tree = nodes3d.tree(world)");

    sound.beginInterruption();
    fixture.runLua("bell = tree:add({components = {sound3d = {sound = 'audio/tone.wav', loop = false}}}) radio = tree:add({position = m.vec3(2, 0, 0), components = {sound3d = {sound = 'audio/tone.wav'}}})");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("local sfx = audio.busStats()[3] return sfx.name .. ' ' .. sfx.playing .. ' ' .. sfx.paused"), "sfx 2 0");
    fixture.frames(120);
    EXPECT_EQ(fixture.lua("return audio.voiceCount()"), "1");

    sound.endInterruption();
    EXPECT_EQ(fixture.lua("local sfx = audio.busStats()[3] return sfx.voices .. ' ' .. sfx.playing"), "1 1");
    fixture.runLua("radio:destroy()");
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return audio.voiceCount()"), "0");
}

} // namespace haylen::lua::audio
