#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "haylen/audio/Sound.hpp"
#include "haylen/audio/Waveform.hpp"
#include "support/TestFiles.hpp"

namespace haylen::audio {

class WaveformTest : public MixerFixture {};

TEST_F(WaveformTest, KeepsTheLowestAndHighestSampleOfEveryChannelInEachColumn) {
    const std::vector<float> samples{0.5F, -0.25F, 0.1F, 0.2F, -0.8F, 0.3F, 0.4F, 0.4F};
    const Waveform waveform = Waveform::measure(Sound::fromSamples(samples, 2, kRate), 2);

    const std::span<const Waveform::Column> columns = waveform.getColumns();
    ASSERT_EQ(columns.size(), 2U);
    EXPECT_FLOAT_EQ(columns[0].low, -0.25F);
    EXPECT_FLOAT_EQ(columns[0].high, 0.5F);
    EXPECT_FLOAT_EQ(columns[1].low, -0.8F);
    EXPECT_FLOAT_EQ(columns[1].high, 0.4F);

    const Waveform::Column whole = waveform.getRange(0.0, 1.0);
    EXPECT_FLOAT_EQ(whole.low, -0.8F);
    EXPECT_FLOAT_EQ(whole.high, 0.5F);
    const Waveform::Column late = waveform.getRange(0.6, 0.7);
    EXPECT_FLOAT_EQ(late.low, -0.8F);
    EXPECT_FLOAT_EQ(late.high, 0.4F);
}

TEST_F(WaveformTest, LeavesTheColumnsThatNoFrameReachesAtZero) {
    const std::vector<float> samples{0.5F, -0.5F};
    const Waveform waveform = Waveform::measure(Sound::fromSamples(samples, 1, kRate), 4);

    const std::span<const Waveform::Column> columns = waveform.getColumns();
    ASSERT_EQ(columns.size(), 4U);
    EXPECT_FLOAT_EQ(columns[0].high, 0.5F);
    EXPECT_FLOAT_EQ(columns[1].low, 0.0F);
    EXPECT_FLOAT_EQ(columns[1].high, 0.0F);
    EXPECT_FLOAT_EQ(columns[2].low, -0.5F);
}

TEST_F(WaveformTest, MeasuresAStreamedSoundAsTheSameSoundDecoded) {
    std::vector<float> samples(4801 * 2);
    for (std::size_t index = 0; index < samples.size(); ++index) {
        samples[index] = static_cast<float>(index % 200) / 200.0F - 0.5F;
    }

    const std::vector<std::uint8_t> file = test::TestFiles::wav(kRate, 2, samples);
    const Waveform decoded = Waveform::measure(decode(file), 7);
    const Waveform streamed = Waveform::measure(stream(makeReader(file)), 7);

    ASSERT_EQ(streamed.getColumns().size(), 7U);
    for (std::size_t index = 0; index < 7; ++index) {
        EXPECT_FLOAT_EQ(streamed.getColumns()[index].low, decoded.getColumns()[index].low);
        EXPECT_FLOAT_EQ(streamed.getColumns()[index].high, decoded.getColumns()[index].high);
    }
}

TEST_F(WaveformTest, RefusesAnEmptySoundAndColumnsOutOfRange) {
    const Sound tone = makeTone(16);
    EXPECT_THROW(static_cast<void>(Waveform::measure(Sound(), 8)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Waveform::measure(tone, 0)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Waveform::measure(tone, Waveform::kMaxColumns + 1)), std::invalid_argument);
}

} // namespace haylen::audio
