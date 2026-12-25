#include "graphics/KtxLevels.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "graphics/KtxTexture.hpp"
#include "graphics/KtxWriter.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/MemoryReader.hpp"

namespace haylen::graphics {

// A texture large enough for frames, with a value of its own in every byte that moves by a row or by a column.
class KtxLevelsTest : public ::testing::Test {
  protected:
    static constexpr int kWidth = 1100;
    static constexpr int kHeight = 1000;

    void SetUp() override {
        for (int level = 0; (kHeight >> level) > 0; ++level) {
            const int width = std::max(kWidth >> level, 1);
            std::vector<std::uint8_t>& bytes = levels.emplace_back();
            for (int place = 0; place < width * (kHeight >> level) * 4; ++place) {
                bytes.push_back(static_cast<std::uint8_t>(place * 7 + place / 251 + level));
            }
        }
    }

    [[nodiscard]] std::vector<std::uint8_t> write() const {
        return KtxWriter::write(KtxWriter::Format::rgba8(true), {.width = kWidth, .height = kHeight}, levels, KtxWriter::kFastestCompression);
    }

    [[nodiscard]] static KtxLevels open(const std::vector<std::uint8_t>& file) {
        std::optional<KtxLevels> opened = KtxLevels::open(std::make_shared<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(file)), 0, file.size(), Image::kMaxSide, "walls/brick.ktx2");
        if (!opened) {
            throw std::runtime_error("The file is no KTX2 file.");
        }

        return *std::move(opened);
    }

    std::vector<std::vector<std::uint8_t>> levels;
};

// A part of a level comes from the frames that hold it alone, also where it starts in one and ends in another, and every reader of the file still finds the whole levels.
TEST_F(KtxLevelsTest, ReadsRowsOfALargeLevelWithoutTheRest) {
    const std::vector<std::uint8_t> file = write();
    KtxLevels opened = open(file);
    ASSERT_TRUE(opened.openRows());

    const std::uint64_t whole = KtxTexture::readLong(file, KtxTexture::kHeaderBytes + 8);
    for (const auto& [level, first, count] : {std::array{0, 0, 64}, std::array{0, 128, 64}, std::array{0, 960, 40}, std::array{0, 60, 10}, std::array{1, 448, 52}, std::array{6, 5, 10}}) {
        const std::vector<std::uint8_t> stored = opened.readRows(level, first, count);
        EXPECT_LT(stored.size(), whole);
        const std::vector<std::byte> rows = opened.decodeRows(level, first, count, stored);
        const auto rowBytes = static_cast<std::ptrdiff_t>(std::max(kWidth >> level, 1)) * 4;
        const auto from = levels[static_cast<std::size_t>(level)].begin() + first * rowBytes;
        const std::vector<std::uint8_t> expected(from, from + count * rowBytes);
        EXPECT_TRUE(std::ranges::equal(std::as_bytes(std::span(expected)), rows)) << "Level " << level << " from row " << first;
    }

    const KtxTexture texture = KtxTexture::read(file, Image::kMaxSide, {});
    ASSERT_EQ(texture.levels.size(), levels.size());
    EXPECT_TRUE(std::ranges::equal(std::as_bytes(std::span(levels.front())), texture.levels.front()));
}

// The table lies at the end of the first level, which ends the file. A table that names other lengths than the level never reaches a reader.
TEST_F(KtxLevelsTest, RefusesATableThatDoesNotFitItsLevel) {
    std::vector<std::uint8_t> file = write();
    file[file.size() - 9 - 8] ^= 1U;
    EXPECT_THROW(static_cast<void>(open(file).openRows()), std::runtime_error);

    std::vector<std::uint8_t> counted = write();
    counted[counted.size() - 9 + 3] = 0x7F;
    EXPECT_THROW(static_cast<void>(open(counted).openRows()), std::runtime_error);
}

} // namespace haylen::graphics
