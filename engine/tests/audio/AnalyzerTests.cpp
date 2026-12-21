#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Analyzer.hpp"

namespace haylen::audio {

class AnalyzerTest : public MixerFixture {
  protected:
    static constexpr std::uint32_t kSize = 1024;

    // A tone whose frequency sits at the middle of one bin, so its energy stays in the bins of the main lobe of the window.
    static constexpr std::size_t kToneBin = 64;
};

TEST_F(AnalyzerTest, FindsAToneInTheBinOfItsFrequency) {
    const auto analyzer = std::make_shared<Analyzer>(Analyzer::Settings{.size = kSize, .smoothing = 0.0F, .maxDecibels = 0.0F});
    mixer.addBusEffect(Mixer::kSfx, analyzer);
    const float frequency = static_cast<float>(kToneBin) * static_cast<float>(kRate) / static_cast<float>(kSize);
    mixer.play(makeSine(frequency), {.loop = true});
    peak(toFrames(0.2F));

    EXPECT_EQ(analyzer->getSampleRate(), kRate);
    EXPECT_FLOAT_EQ(analyzer->getBinWidth() * static_cast<float>(kToneBin), frequency);

    std::vector<float> levels(analyzer->getBins());
    ASSERT_EQ(analyzer->readFrequencies(levels), levels.size());
    const auto loudest = static_cast<std::size_t>(std::distance(levels.begin(), std::ranges::max_element(levels)));
    EXPECT_EQ(loudest, kToneBin);
    EXPECT_GT(levels[kToneBin], 0.7F);
    EXPECT_LT(levels[kToneBin * 4], 0.1F);

    std::vector<float> waveform(kSize);
    ASSERT_EQ(analyzer->readWaveform(waveform), waveform.size());
    const float loudestSample = std::ranges::max(waveform, {}, [](float sample) { return std::abs(sample); });
    EXPECT_GT(std::abs(loudestSample), 0.3F);
    EXPECT_LE(std::abs(loudestSample), 0.5F + 1e-4F);
}

TEST_F(AnalyzerTest, ReadsSilenceAsZeroWithoutNan) {
    const auto analyzer = std::make_shared<Analyzer>(Analyzer::Settings{.size = kSize});
    std::vector<float> levels(analyzer->getBins(), -1.0F);
    std::vector<float> waveform(kSize, -1.0F);
    EXPECT_EQ(analyzer->readFrequencies(levels), levels.size());
    EXPECT_TRUE(std::ranges::all_of(levels, [](float level) { return level == 0.0F; }));

    mixer.addBusEffect(Mixer::kMaster, analyzer);
    peak(toFrames(0.1F));
    std::ranges::fill(levels, -1.0F);
    EXPECT_EQ(analyzer->readFrequencies(levels), levels.size());
    EXPECT_EQ(analyzer->readWaveform(waveform), waveform.size());
    EXPECT_TRUE(std::ranges::all_of(levels, [](float level) { return level == 0.0F; }));
    EXPECT_TRUE(std::ranges::all_of(waveform, [](float sample) { return sample == 0.0F; }));

    // A shorter view takes the newest values that fit.
    std::vector<float> few(8, -1.0F);
    EXPECT_EQ(analyzer->readWaveform(few), few.size());
    EXPECT_TRUE(std::ranges::all_of(few, [](float sample) { return sample == 0.0F; }));
}

TEST_F(AnalyzerTest, RefusesSettingsOutsideTheirRanges) {
    EXPECT_THROW(Analyzer({.size = 1000}), std::invalid_argument);
    EXPECT_THROW(Analyzer({.size = 16}), std::invalid_argument);
    EXPECT_THROW(Analyzer({.size = 65536}), std::invalid_argument);
    EXPECT_THROW(Analyzer({.smoothing = 1.5F}), std::invalid_argument);
    EXPECT_THROW(Analyzer({.minDecibels = -20.0F, .maxDecibels = -30.0F}), std::invalid_argument);

    Analyzer analyzer({});
    EXPECT_THROW(analyzer.setMinDecibels(-30.0F), std::invalid_argument);
    EXPECT_THROW(analyzer.setMaxDecibels(-100.0F), std::invalid_argument);
    EXPECT_THROW(analyzer.setSmoothing(std::nanf("")), std::invalid_argument);
    analyzer.setMaxDecibels(0.0F);
    EXPECT_EQ(analyzer.getMaxDecibels(), 0.0F);
}

} // namespace haylen::audio
