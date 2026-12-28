#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "audio/OpusStream.hpp"
#include "audio/SoundData.hpp"
#include "haylen/audio/Decoder.hpp"
#include "haylen/audio/Sound.hpp"
#include "support/AudioFiles.hpp"
#include "support/OggPages.hpp"

namespace haylen::audio {

// Reads Ogg Opus files that an encoder wrote: half a second of a tone of 440 hertz with a last packet that the sound fills in part, and twelve seconds of notes and clicks over many pages.
class OpusStreamTest : public MixerFixture {
  protected:
    // The frames that a decoder that starts within the file needs until it gives the same sound as one that read it from the start.
    static constexpr std::uint64_t kPreroll = 19200;

    // The step of a sample of 16 bits, which the two differ by less than.
    static constexpr float kSettled = 1.0F / 32768.0F;

    [[nodiscard]] static std::string findRefusal(const std::vector<std::uint8_t>& file) {
        try {
            static_cast<void>(decode(file));
        } catch (const std::runtime_error& error) {
            return error.what();
        }

        return {};
    }

    [[nodiscard]] static bool isClose(std::span<const float> first, std::span<const float> second) {
        return std::ranges::equal(first, second, [](float one, float other) { return std::abs(one - other) < kSettled; });
    }
};

// The encoder puts frames before the sound and fills its last packet, and none of them play, so the file holds the frames of the tone in their places and loops without a seam.
TEST_F(OpusStreamTest, GivesExactlyTheFramesThatWereEncoded) {
    static constexpr std::uint64_t kFrames = 24123;
    const Sound tone = decode(test::AudioFiles::read("tone.opus"));
    ASSERT_EQ(tone.getFrameCount(), kFrames);
    ASSERT_EQ(tone.getSampleRate(), 48000U);
    ASSERT_EQ(tone.getChannels(), 1U);
    EXPECT_EQ(stream(makeReader(test::AudioFiles::read("tone.opus"))).getFrameCount(), kFrames);

    const std::vector<float>& samples = tone.getData()->getContent()->samples;
    for (std::size_t frame = 0; frame < samples.size(); ++frame) {
        const double expected = 0.5 * std::sin(2.0 * std::numbers::pi * 440.0 * static_cast<double>(frame) / 48000.0);
        ASSERT_NEAR(samples[frame], expected, 0.05) << frame;
    }
}

TEST_F(OpusStreamTest, SeeksToTheFrameThroughThePagesBeforeIt) {
    const std::vector<std::uint8_t> file = test::AudioFiles::read("notes.opus");
    const Sound decoded = decode(file);
    const std::vector<float>& expected = decoded.getData()->getContent()->samples;
    const std::uint64_t length = decoded.getFrameCount();
    const std::uint32_t channels = decoded.getChannels();
    OpusStream opus(makeReader(file));

    std::vector<std::uint64_t> frames{length / 2, 0, 1, 311, 312, kPreroll - 1, kPreroll, length - 1, length / 3, 7, length - 2000};
    for (std::uint64_t step = 1; step <= 40; ++step) {
        frames.push_back(step * 2654435761U % length);
    }

    std::vector<float> block(std::size_t{3000} * channels);
    for (const std::uint64_t frame : frames) {
        ASSERT_TRUE(opus.seek(frame)) << frame;
        const std::uint64_t count = opus.read(block);
        ASSERT_EQ(count, std::min<std::uint64_t>(3000, length - frame)) << frame;
        EXPECT_TRUE(isClose(std::span(block).first(count * channels), std::span(expected).subspan(frame * channels, count * channels))) << frame;
    }

    EXPECT_TRUE(opus.seek(length));
    EXPECT_EQ(opus.read(block), 0U);
    EXPECT_FALSE(opus.seek(length + 1));

    // A loop goes back to the first frame, where the decoder starts as it did the first time.
    ASSERT_TRUE(opus.seek(0));
    ASSERT_EQ(opus.read(block), 3000U);
    EXPECT_TRUE(std::equal(block.begin(), block.end(), expected.begin()));
}

// A file cut out of a longer one, as the recording of a station is, starts at the granule position where the cut was.
TEST_F(OpusStreamTest, StartsAFileCutOutOfALongerOneAtItsCut) {
    const std::vector<std::uint8_t> file = test::AudioFiles::read("notes.opus");
    const std::vector<std::size_t> pages = test::OggPages::find(file);
    ASSERT_GT(pages.size(), 8U);
    const std::optional<OggPage> before = OggPage::parse(std::span(file).subspan(pages[4]));
    ASSERT_TRUE(before);

    std::vector<std::uint8_t> cut(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(pages[2]));
    cut.insert(cut.end(), file.begin() + static_cast<std::ptrdiff_t>(pages[5]), file.end());
    const Sound whole = decode(file);
    const Sound rest = decode(cut);
    ASSERT_EQ(rest.getFrameCount(), whole.getFrameCount() - before->getGranule());
    EXPECT_EQ(stream(makeReader(cut)).getFrameCount(), rest.getFrameCount());

    const std::size_t settled = kPreroll * whole.getChannels();
    const std::span<const float> samples = rest.getData()->getContent()->samples;
    const std::span<const float> original = whole.getData()->getContent()->samples;
    EXPECT_TRUE(isClose(samples.subspan(settled), original.last(samples.size() - settled)));
}

// The tags of a file hold its cover, which may take megabytes, and none of it stays in memory.
TEST_F(OpusStreamTest, PassesOverTheCoverOfAFile) {
    const std::vector<std::uint8_t> file = test::AudioFiles::read("tone.opus");
    const std::vector<std::size_t> pages = test::OggPages::find(file);
    ASSERT_GT(pages.size(), 2U);

    const std::vector<std::uint8_t> tags = test::OggPages::makeHeader(file, std::vector<std::uint8_t>(3000000, 'P'));
    std::vector<std::uint8_t> covered(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(pages[1]));
    covered.insert(covered.end(), tags.begin(), tags.end());
    covered.insert(covered.end(), file.begin() + static_cast<std::ptrdiff_t>(pages[2]), file.end());
    EXPECT_EQ(decode(covered).getData()->getContent()->samples, decode(file).getData()->getContent()->samples);
}

TEST_F(OpusStreamTest, RefusesADamagedFile) {
    static constexpr std::string_view kDamaged = "The Ogg file is damaged. Export the sound again, or copy the file again from where it came.";
    const std::vector<std::uint8_t> file = test::AudioFiles::read("tone.opus");
    const std::vector<std::size_t> pages = test::OggPages::find(file);
    for (const std::size_t page : pages) {
        std::vector<std::uint8_t> damaged = file;
        damaged[page + test::OggPages::getSize(file, page) - 1] ^= 0x10U;
        EXPECT_EQ(findRefusal(damaged), kDamaged) << page;
    }

    // A header that its page signs may still name a version, channels or a table that no decoder takes.
    struct Header {
        std::size_t byte;
        std::uint8_t value;
        std::string_view refusal;
    };

    static constexpr std::string_view kNoOpus = "The audio data does not decode as an Ogg Opus file.";
    const std::size_t packet = 27 + file[26];
    for (const Header& header : {Header{8, 0x10, kNoOpus}, Header{9, 0, kNoOpus}, Header{9, 6, kNoOpus}, Header{18, 1, kNoOpus}, Header{18, 2, "The Ogg Opus file holds a sound field, which has no speakers. Export the sound in stereo or in a layout of speakers up to 7.1."}}) {
        std::vector<std::uint8_t> changed = file;
        changed[packet + header.byte] = header.value;
        test::OggPages::sign(changed, 0);
        EXPECT_EQ(findRefusal(changed), header.refusal) << header.byte;
    }

    EXPECT_EQ(findRefusal({file.begin(), file.begin() + static_cast<std::ptrdiff_t>(pages[1])}), "The Ogg Opus file ends before its sound. Export the sound again, or copy the file again from where it came.");

    // A download that stopped early plays the pages that it holds.
    const std::vector<std::uint8_t> notes = test::AudioFiles::read("notes.opus");
    const Sound shorter = decode({notes.begin(), notes.end() - 100});
    EXPECT_GT(shorter.getFrameCount(), 0U);
    EXPECT_LT(shorter.getFrameCount(), decode(notes).getFrameCount());
}

} // namespace haylen::audio
