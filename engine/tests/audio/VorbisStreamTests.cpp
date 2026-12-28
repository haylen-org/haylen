#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <thread>
#include <vector>

#include "audio/MixerFixture.hpp"
#include "audio/VorbisStream.hpp"
#include "support/AudioFiles.hpp"

namespace haylen::audio {

class VorbisStreamTest : public MixerFixture {};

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

} // namespace haylen::audio
