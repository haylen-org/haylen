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
#include <utility>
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

    [[nodiscard]] static bool refusesWhole(const std::vector<std::uint8_t>& file) {
        try {
            static_cast<void>(KtxTexture::read(file, Image::kMaxSide, {}));
            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
    }

    [[nodiscard]] static bool refusesRows(const std::vector<std::uint8_t>& file) {
        try {
            KtxLevels opened = open(file);
            if (!opened.openRows()) {
                return true;
            }

            for (int first = 0; first < kHeight; first += 64) {
                const int count = std::min(64, kHeight - first);
                static_cast<void>(opened.decodeRows(0, first, count, opened.readRows(0, first, count)));
            }

            return false;
        } catch (const std::runtime_error&) {
            return true;
        }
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

// The table lies at the end of the first level, which ends the file: the header of its frame, two lengths for each of the 16 frames, their count, a byte of flags and the number of the format. A table that disagrees with the level index or with the frames refuses the file, read whole or in rows, and never makes a reader take other bytes.
TEST_F(KtxLevelsTest, RefusesATableThatDisagreesWithItsLevel) {
    struct Damage {
        const char* what = "";
        std::vector<std::pair<std::size_t, std::uint32_t>> words;
    };

    const std::vector<std::uint8_t> file = write();
    const std::size_t end = file.size();
    const std::size_t entries = end - 9 - std::size_t{16} * 8;
    const std::uint32_t length = KtxTexture::readWord(file, entries);
    const std::uint32_t next = KtxTexture::readWord(file, entries + 8);
    const std::uint32_t plain = KtxTexture::readWord(file, entries + 4);
    const std::vector<Damage> damages{
        {"a frame longer than the file", {{entries, 0xFFFFFFF0U}}}, {"a frame that is empty", {{entries, 0}}}, {"a frame that starts a byte late", {{entries, length + 1}, {entries + 8, next - 1}}}, {"a frame with more rows than it holds", {{entries + 4, plain + 4}, {entries + 12, plain - 4}}}, {"a plain length past the level", {{entries + 4, 0xFFFFFFFFU}}}, {"no frame", {{end - 9, 0}}}, {"one frame less", {{end - 9, 15}}}, {"more frames than the file has room for", {{end - 9, 0x7FFFFFFFU}}}, {"another header", {{entries - 8, 0x184D2A50U}}},
    };

    EXPECT_FALSE(refusesWhole(file));
    EXPECT_FALSE(refusesRows(file));
    for (const Damage& damage : damages) {
        std::vector<std::uint8_t> damaged = file;
        for (const auto& [offset, word] : damage.words) {
            for (std::size_t index = 0; index < 4; ++index) {
                damaged[offset + index] = static_cast<std::uint8_t>(word >> (8U * index));
            }
        }

        EXPECT_TRUE(refusesWhole(damaged)) << damage.what;
        EXPECT_TRUE(refusesRows(damaged)) << damage.what;
    }

    // A level whose place and length reach past the file, whose sum wraps to a place inside it.
    std::vector<std::uint8_t> wrapped = file;
    std::fill_n(wrapped.begin() + KtxTexture::kHeaderBytes + 8, 8, std::uint8_t{0xFF});
    EXPECT_TRUE(refusesWhole(wrapped));
    EXPECT_TRUE(refusesRows(wrapped));
}

} // namespace haylen::graphics
