#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <numeric>
#include <span>
#include <vector>

#include "gpu/support/GraphicsFixture.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics {

class GpuBufferReadTest : public test::GraphicsFixture {};

// The reads of a frame each answer with the bytes of their own range, small ones, a large one and one of indices alike, also while the reads of the frames before still copy and when a later frame asks for more.
TEST_P(GpuBufferReadTest, AnswersEveryReadOfAFrameWithItsOwnBytes) {
    using Words = std::vector<std::uint32_t>;
    const core::LifetimeSource reading;
    std::uint32_t next = 1;
    std::size_t asked = 0;
    std::size_t answered = 0;
    // clang-format off
    const auto ask = [&](std::size_t count, const Buffer::Usage& usage) {
        Words words(count + 1);
        std::iota(words.begin(), words.end(), next);
        next += static_cast<std::uint32_t>(words.size());
        const Buffer buffer = getGraphics().createBuffer(std::as_bytes(std::span(words)), {.usage = usage, .label = "haylen-test-read"});
        const Words expected(words.begin() + 1, words.end());
        getGraphics().readBuffer(buffer, sizeof(std::uint32_t), count * sizeof(std::uint32_t), [&answered, expected](const core::Result<std::vector<std::uint8_t>>& bytes) {
            ++answered;
            ASSERT_TRUE(bytes.isOk()) << bytes.getFailure().message;
            Words read(bytes.getValue().size() / sizeof(std::uint32_t));
            std::memcpy(read.data(), bytes.getValue().data(), bytes.getValue().size());
            EXPECT_EQ(read, expected);
        }, reading.getLifetime());
        ++asked;
    };
    // clang-format on

    for (std::size_t frame = 1; frame <= 5; ++frame) {
        for (std::size_t index = 0; index < frame * 8; ++index) {
            ask(1 + (index % 7), {.vertex = true, .copySource = true});
        }

        ask(20000, {.vertex = true, .copySource = true});
        ask(6, {.index = true, .copySource = true});
        playFrame();
    }

    playUntil([&] { return answered == asked; });
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuBufferReadTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuBufferReadTest);

} // namespace haylen::graphics
