#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <numeric>
#include <optional>
#include <random>
#include <span>
#include <string>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/GpuAlgorithms.hpp"

namespace haylen::graphics {

// The algorithms over buffers on the device of each graphics API with compute programs, whose results match the same work on the CPU for no numbers, one, one more than a workgroup takes and enough for every level of the sums.
class GpuAlgorithmsTest : public test::Renderer3DFixture {
  protected:
    using Words = std::vector<std::uint32_t>;

    static constexpr std::array<std::size_t, 4> kCounts{0, 1, 1025, std::size_t{1} << 20U};

    void SetUp() override {
        Renderer3DFixture::SetUp();
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        if (const std::optional<std::string> refusal = GpuAlgorithms::getRefusal(fixture->engine().getGraphics().getGpu().getCapabilities())) {
            GTEST_SKIP() << *refusal;
        }
    }

    [[nodiscard]] GpuAlgorithms& algorithms() {
        return fixture->engine().getFrameComposer().getAlgorithms();
    }

    // The buffer holds one word more than the numbers, so no numbers have a buffer too.
    [[nodiscard]] Buffer makeBuffer(Words words) {
        words.push_back(kGuard);
        return fixture->engine().getGraphics().createBuffer(std::as_bytes(std::span(words)), {.usage = {.storage = true, .copySource = true}, .update = Buffer::Update::Dynamic, .label = "haylen-test-numbers"});
    }

    // Reads the numbers after the algorithms of the frame, and checks that none of them wrote past the last number.
    [[nodiscard]] Words read(const Buffer& buffer) {
        Words words(buffer.getSize() / sizeof(std::uint32_t));
        bool done = false;
        const core::LifetimeSource reading;
        // clang-format off
        fixture->engine().getGraphics().readBuffer(buffer, 0, buffer.getSize(), [&](const core::Result<std::vector<std::uint8_t>>& bytes) {
            if (bytes.isOk()) {
                std::memcpy(words.data(), bytes.getValue().data(), buffer.getSize());
            } else {
                ADD_FAILURE() << bytes.getFailure().message;
            }

            done = true;
        }, reading.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read never finished.";
        EXPECT_EQ(words.back(), kGuard) << "An algorithm wrote past the last number.";
        words.pop_back();
        return words;
    }

    [[nodiscard]] Words makeNumbers(std::size_t count, const std::function<std::uint32_t(std::uint32_t)>& make) {
        Words words(count);
        std::ranges::generate(words, [this, &make] { return make(static_cast<std::uint32_t>(random())); });
        return words;
    }

    [[nodiscard]] static Words makeIndices(std::size_t count) {
        Words indices(count);
        std::iota(indices.begin(), indices.end(), 0U);
        return indices;
    }

    // Each value is the index that its key had, so the sorted values tell where every key came from.
    static void expectSorted(const Words& keys, const Words& sortedKeys, Words values, const std::function<bool(std::uint32_t, std::uint32_t)>& before) {
        ASSERT_EQ(sortedKeys.size(), keys.size());
        ASSERT_EQ(values.size(), keys.size());
        for (std::size_t index = 0; index < keys.size(); ++index) {
            ASSERT_LT(values[index], keys.size()) << "The value " << index;
            ASSERT_EQ(sortedKeys[index], keys[values[index]]) << "The key " << index << " left its value.";
            ASSERT_FALSE(index > 0 && before(sortedKeys[index], sortedKeys[index - 1])) << "The key " << index << " of " << keys.size() << " is out of its order.";
        }

        std::ranges::sort(values);
        EXPECT_EQ(values, makeIndices(keys.size())) << "A value left or came twice.";
    }

    static constexpr std::uint32_t kGuard = 0xC0DEC0DEU;

    std::mt19937 random{48};
};

TEST_P(GpuAlgorithmsTest, SortsKeysOfEveryTypeWithTheirValues) {
    const auto asFloat = [](std::uint32_t word) { return std::bit_cast<float>(word); };
    for (const std::size_t count : kCounts) {
        // Few different keys tell whether equal ones keep their order.
        const Words small = makeNumbers(count, [](std::uint32_t word) { return word % 100; });
        const Buffer smallKeys = makeBuffer(small);
        const Buffer smallValues = makeBuffer(makeIndices(count));
        algorithms().sort(smallKeys, {.values = smallValues, .count = count, .bits = 7});
        const Words order = read(smallValues);
        expectSorted(small, read(smallKeys), order, std::less<>());
        for (std::size_t index = 1; index < order.size(); ++index) {
            ASSERT_TRUE(small[order[index - 1]] != small[order[index]] || order[index - 1] < order[index]) << "The equal keys at " << index << " changed their order.";
        }

        const Words floats = makeNumbers(count, [](std::uint32_t word) { return std::bit_cast<std::uint32_t>((static_cast<float>(word % 2000001) - 1000000.0F) / 1024.0F); });
        const Buffer floatKeys = makeBuffer(floats);
        const Buffer floatValues = makeBuffer(makeIndices(count));
        algorithms().sort(floatKeys, {.values = floatValues, .count = count, .type = GpuAlgorithms::Type::Float, .descending = true});
        expectSorted(floats, read(floatKeys), read(floatValues), [&asFloat](std::uint32_t left, std::uint32_t right) { return asFloat(left) > asFloat(right); });

        const Words integers = makeNumbers(count, [](std::uint32_t word) { return word; });
        const Buffer integerKeys = makeBuffer(integers);
        const Buffer integerValues = makeBuffer(makeIndices(count));
        algorithms().sort(integerKeys, {.values = integerValues, .count = count, .method = GpuAlgorithms::SortMethod::Bitonic, .type = GpuAlgorithms::Type::Int});
        expectSorted(integers, read(integerKeys), read(integerValues), [](std::uint32_t left, std::uint32_t right) { return static_cast<std::int32_t>(left) < static_cast<std::int32_t>(right); });
    }
}

// The starts of a counting sort tell where the keys of each cell lie, as the neighbors of a grid are found.
TEST_P(GpuAlgorithmsTest, SortsCellsAndTellsWhereEachOneStarts) {
    constexpr std::size_t kCells = 3000;
    for (const std::size_t count : kCounts) {
        const Words cells = makeNumbers(count, [](std::uint32_t word) { return static_cast<std::uint32_t>(word % kCells); });
        const Buffer keys = makeBuffer(cells);
        const Buffer values = makeBuffer(makeIndices(count));
        const Buffer starts = makeBuffer(Words(kCells + 1));
        algorithms().sort(keys, {.values = values, .count = count, .method = GpuAlgorithms::SortMethod::Counting, .keyCount = kCells, .starts = starts});
        const Words sorted = read(keys);
        expectSorted(cells, sorted, read(values), std::less<>());

        Words expected(kCells + 1);
        for (std::size_t cell = 0; cell <= kCells; ++cell) {
            expected[cell] = static_cast<std::uint32_t>(std::ranges::lower_bound(sorted, static_cast<std::uint32_t>(cell)) - sorted.begin());
        }

        EXPECT_EQ(read(starts), expected) << count << " keys.";
    }
}

// The algorithms of one frame follow one another, so a reduction reads the sums that the scan before it wrote.
TEST_P(GpuAlgorithmsTest, SumsReducesAndCompactsAsTheCpuDoes) {
    for (const std::size_t count : kCounts) {
        const Words numbers = makeNumbers(count, [](std::uint32_t word) { return word % 1000; });
        const Buffer source = makeBuffer(numbers);
        const Buffer before = makeBuffer(Words(count));
        const Buffer upTo = makeBuffer(numbers);
        const Buffer highest = makeBuffer(Words(2));
        algorithms().scan(source, {.target = before, .count = count});
        algorithms().scan(upTo, {.count = count, .inclusive = true});
        algorithms().reduce(upTo, highest, {.count = count, .operation = GpuAlgorithms::Operation::Maximum, .offset = 4});

        Words sums(count);
        std::exclusive_scan(numbers.begin(), numbers.end(), sums.begin(), 0U);
        EXPECT_EQ(read(before), sums) << count << " numbers.";
        std::inclusive_scan(numbers.begin(), numbers.end(), sums.begin());
        EXPECT_EQ(read(upTo), sums) << count << " numbers.";
        EXPECT_EQ(read(highest), (Words{0, sums.empty() ? 0U : sums.back()})) << count << " numbers.";

        const Words flags = makeNumbers(count, [](std::uint32_t word) { return word % 3; });
        const Buffer marked = makeBuffer(flags);
        const Buffer kept = makeBuffer(Words(count));
        const Buffer places = makeBuffer(Words(count));
        const Buffer counter = makeBuffer(Words(1));
        algorithms().compact(marked, kept, {.source = source, .count = count, .counter = counter});
        algorithms().compact(marked, places, {.count = count});

        Words expectedNumbers;
        Words expectedPlaces;
        for (std::size_t index = 0; index < count; ++index) {
            if (flags[index] != 0) {
                expectedNumbers.push_back(numbers[index]);
                expectedPlaces.push_back(static_cast<std::uint32_t>(index));
            }
        }

        EXPECT_EQ(read(counter), Words{static_cast<std::uint32_t>(expectedPlaces.size())}) << count << " flags.";
        expectedNumbers.resize(count);
        expectedPlaces.resize(count);
        EXPECT_EQ(read(kept), expectedNumbers) << count << " flags.";
        EXPECT_EQ(read(places), expectedPlaces) << count << " flags.";
    }
}

TEST_P(GpuAlgorithmsTest, CountsTheNumbersOfEachBin) {
    for (const std::size_t count : kCounts) {
        // Whole numbers from -8 to 24 over bins of a width of 2 from 0 to 16, so every border has numbers of its own.
        const Words numbers = makeNumbers(count, [](std::uint32_t word) { return std::bit_cast<std::uint32_t>(static_cast<float>(word % 33) - 8.0F); });
        const Buffer bins = makeBuffer(Words(8));
        algorithms().histogram(makeBuffer(numbers), bins, {.count = count, .maximum = 16.0F, .bins = 8});
        Words expected(8);
        for (const std::uint32_t word : numbers) {
            const float number = std::bit_cast<float>(word);
            if (number >= 0.0F && number <= 16.0F) {
                ++expected[std::min<std::size_t>(static_cast<std::size_t>(number / 2.0F), 7)];
            }
        }

        EXPECT_EQ(read(bins), expected) << count << " numbers.";
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuAlgorithmsTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuAlgorithmsTest);

} // namespace haylen::graphics
