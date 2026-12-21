#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/core/ByteWriter.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::audio {

class BinauralLuaTest : public haylen::audio::MixerFixture {
  protected:
    // Writes a `.hrtf` file of one direction ahead whose ears hear the sound at once.
    [[nodiscard]] static std::string writeHead() {
        haylen::core::ByteWriter writer;
        for (const std::uint32_t field : {0x46545248U, 1U, kRate, 1U, 1U}) {
            writer.writeInteger(field);
        }
        for (const float value : {0.0F, 0.0F, 1.0F, 1.0F}) {
            writer.writeFloat(value);
        }

        const std::span<const std::byte> bytes = writer.getBytes();
        std::string file(bytes.size(), '\0');
        for (std::size_t index = 0; index < bytes.size(); ++index) {
            file[index] = static_cast<char>(bytes[index]);
        }

        return file;
    }
};

TEST_F(BinauralLuaTest, ChoosesHowVoicesSoundFromTheirPlaceAndTakesTheResponsesOfAHead) {
    const std::vector<std::uint8_t> hum = test::TestFiles::wav(kRate, 1, makeSignal(4800, 1, 0.5F));
    test::LuaFixture fixture({{"content/sfx/hum.wav", std::string(hum.begin(), hum.end())}});
    fixture.runLua("audio = require('haylen.audio') collections = require('haylen.collections') hum = require('haylen.assets').load('sfx/hum.wav')");

    EXPECT_EQ(fixture.lua("return audio.headphones() .. ' ' .. audio.busPanningModel('master')"), "unknown inherit");
    fixture.runLua("audio.setBusPanningModel('sfx', 'hrtf') voice = audio.play(hum, {loop = true, position = {0, 2, -2}, panningModel = 'speakers'})");
    EXPECT_EQ(fixture.lua("return audio.busPanningModel('sfx') .. ' ' .. voice.panningModel"), "hrtf speakers");
    fixture.runLua("voice.panningModel = 'inherit'");
    EXPECT_EQ(fixture.lua("local mix = voice.spatialMix return string.format('%s %.3f %.3f %.3f', voice.panningModel, mix.azimuth, mix.elevation, mix.distance)"), "inherit 0.000 0.785 2.828");

    // clang-format off
    EXPECT_EQ(fixture.lua(R"(
        local left = collections.newFloatBuffer(16)
        left[1] = 1
        local set = audio.newHrtfSet({responses = {
            {azimuth = -math.pi / 2, left = left, right = {0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}},
            {azimuth = math.pi / 2, left = {0, 0, 0, 0, 0.5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}, right = left},
        }})
        audio.setHrtfSet(set)
        local kept = audio.hrtfSet() == set
        audio.setHrtfSet(nil)
        return table.concat({set.sampleRate, set.length, set.responseCount, tostring(kept), tostring(audio.hrtfSet())}, ' ')
    )"), "48000 16 2 true nil");
    // clang-format on

    EXPECT_NE(fixture.lua("audio.setHrtfSet(audio.newHrtfSet({sampleRate = 44100, responses = {{left = {1}, right = {1}}}}))").find("The responses of a head must have the sample rate of the audio, 48000 hertz, not 44100."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newHrtfSet({responses = {{left = {1}}}})").find("Each response of \"audio.newHrtfSet\" needs the samples of both ears in \"left\" and \"right\"."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newHrtfSet({responses = {{left = {0}, right = {0}}}})").find("A response of a head is silent in both ears."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newHrtfSet({})").find("The option \"responses\" of \"audio.newHrtfSet\" needs the list of the responses of the head."), std::string::npos);
    EXPECT_NE(fixture.lua("audio.newHrtfSet({responses = {{left = {'a'}, right = {1}}}})").find("The samples of the left ear are a list of numbers, and entry 1 is not a number."), std::string::npos);
    EXPECT_NE(fixture.lua("voice.panningModel = 'binaural'").find("binaural"), std::string::npos);
}

TEST_F(BinauralLuaTest, LoadsTheResponsesOfAHeadFromAFileOfTheContent) {
    test::LuaFixture fixture({{"content/heads/listener.hrtf", writeHead()}, {"content/heads/broken.hrtf", "HRTF"}});
    fixture.runLua("audio = require('haylen.audio') assets = require('haylen.assets') set = assets.load('heads/listener.hrtf') audio.setHrtfSet(set)");
    EXPECT_EQ(fixture.lua("return table.concat({set.sampleRate, set.length, set.responseCount, tostring(audio.hrtfSet() == set)}, ' ')"), "48000 1 1 true");
    EXPECT_NE(fixture.lua("assets.load('heads/broken.hrtf')").find("The file of a head \"heads/broken.hrtf\" is damaged or was not made by this version of Haylen."), std::string::npos);
}

} // namespace haylen::lua::audio
