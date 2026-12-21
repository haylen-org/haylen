#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::audio {

class AnalyzerLuaTest : public haylen::audio::MixerFixture {
  protected:
    // An engine whose mixer keeps time without sound, as the headless platform does, with a sound that holds 0.5 for a tenth of a second, whose energy sits in the lowest bin.
    [[nodiscard]] static std::unique_ptr<test::LuaFixture> makeEngine() {
        const std::vector<std::uint8_t> hum = test::TestFiles::wav(kRate, 1, makeSignal(4800, 1, 0.5F));
        auto fixture = std::make_unique<test::LuaFixture>(std::map<std::string, std::string>{{"content/sfx/hum.wav", std::string(hum.begin(), hum.end())}});
        fixture->runLua("audio = require('haylen.audio') collections = require('haylen.collections') hum = require('haylen.assets').load('sfx/hum.wav')");
        return fixture;
    }
};

TEST_F(AnalyzerLuaTest, MeasuresTheBusItJoinsIntoFloatBuffers) {
    const auto fixture = makeEngine();
    fixture->runLua("analyzer = audio.newEffect('analyzer', {size = 256, smoothing = 0, maxDecibels = 0}) audio.addBusEffect('master', analyzer) audio.play(hum)");
    fixture->frames(2);
    EXPECT_EQ(fixture->lua("return table.concat({analyzer.size, analyzer.bins, analyzer.sampleRate, analyzer.binWidth, tostring(analyzer.attached), tostring(audio.busEffects('master')[2] == analyzer)}, ' ')"), "256 128 48000 187.5 true true");

    // clang-format off
    EXPECT_EQ(fixture->lua(R"(
        local levels = collections.newFloatBuffer(128)
        local samples = collections.newFloatBuffer(256)
        local bins = analyzer:frequencies(levels)
        local count = analyzer:waveform(samples)
        return table.concat({bins, count, tostring(levels[1] > 0.5), tostring(levels[1] > levels[64]), string.format('%.2f', samples[256])}, ' ')
    )"), "128 256 true true 0.50");
    // clang-format on

    fixture->runLua("analyzer.smoothing = 0.5 analyzer.minDecibels = -80");
    EXPECT_EQ(fixture->lua("return analyzer.smoothing .. ' ' .. analyzer.minDecibels"), "0.5 -80.0");
    EXPECT_NE(fixture->lua("analyzer.minDecibels = 10").find("The minimum decibels of an audio analyzer must be below its maximum decibels, and both must be finite."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffect('analyzer', {size = 100})").find("The size of an audio analyzer must be a power of two from 32 to 32768."), std::string::npos);
    EXPECT_NE(fixture->lua("audio.newEffect('analyzer', {window = 'hann'})").find("Unknown option \"window\"."), std::string::npos);
}

} // namespace haylen::lua::audio
