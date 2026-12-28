#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "audio/VorbisStream.hpp"
#include "support/AudioFiles.hpp"
#include "support/OggPages.hpp"

namespace haylen::audio {

class VorbisStreamTest : public MixerFixture {
  protected:
    // Reads a file to its end and returns its frames.
    [[nodiscard]] static std::uint64_t countFrames(std::vector<std::uint8_t> file) {
        VorbisStream stream(makeReader(std::move(file)));
        std::vector<float> samples(std::size_t{4096} * stream.getChannels());
        std::uint64_t frames = 0;
        while (const std::uint64_t count = stream.read(samples)) {
            frames += count;
        }

        return frames;
    }
};

// The file asks for the largest table of partitions that the format allows, 8 MiB, more than the stack of a thread that the worker pools and this test start.
TEST_F(VorbisStreamTest, DecodesAFileWhoseTableIsLargerThanTheStackOfAWorker) {
    VorbisStream stream(makeReader(test::AudioFiles::read("partitions.ogg")));
    ASSERT_EQ(stream.getChannels(), 16U);

    std::vector<float> samples(std::size_t{8192} * stream.getChannels(), 1.0F);
    std::uint64_t frames = 0;
    std::thread worker([&] { frames = stream.read(samples); });
    worker.join();
    EXPECT_EQ(frames, 8192U);
    EXPECT_EQ(samples, std::vector<float>(samples.size(), 0.0F));
}

// The counts of these headers wrap to a small block that their values do not fit, and a code of a length that no code has ends the headers halfway.
TEST_F(VorbisStreamTest, RefusesTheCountsOfDamagedHeaders) {
    for (const std::string_view name : {"damaged-comments.ogg", "damaged-codebook.ogg", "damaged-lengths.ogg"}) {
        EXPECT_THROW(static_cast<void>(countFrames(test::AudioFiles::read(name))), std::runtime_error) << name;
    }
}

TEST_F(VorbisStreamTest, PassesAPacketWithoutBytes) {
    EXPECT_EQ(countFrames(test::AudioFiles::read("empty-packet.ogg")), 384U);
}

// A sound goes on at the page after its damage, wherever the window that the stream reads the file into ends.
TEST_F(VorbisStreamTest, GoesOnAfterADamagedPage) {
    const std::vector<std::uint8_t> file = test::AudioFiles::read("notes.ogg");
    const std::uint64_t whole = countFrames(file);
    const std::vector<std::size_t> pages = test::OggPages::find(file);
    ASSERT_GT(pages.size(), 4U);
    for (std::size_t page = 2; page + 2 < pages.size(); ++page) {
        std::vector<std::uint8_t> damaged = file;
        const std::size_t middle = pages[page] + test::OggPages::getSize(file, pages[page]) / 2;
        std::fill_n(damaged.begin() + static_cast<std::ptrdiff_t>(middle), 64, std::uint8_t{0xFF});
        test::OggPages::sign(damaged, pages[page]);
        EXPECT_GT(countFrames(std::move(damaged)), whole - whole / 4) << "The page " << page << " is damaged.";
    }
}

} // namespace haylen::audio
