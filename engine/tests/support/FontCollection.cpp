#include "support/FontCollection.hpp"

#include <algorithm>
#include <filesystem>
#include <stdexcept>
#include <string>

#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::test {

std::vector<std::uint8_t> FontCollection::read(std::string_view name) {
    return TestFiles::read(TestPaths::getData() / "fonts" / name);
}

std::vector<std::uint8_t> FontCollection::build(std::span<const std::vector<std::uint8_t>> fonts) {
    const std::size_t header = 12 + 4 * fonts.size();
    std::vector<std::uint8_t> collection(header, 0);
    writeBigEndian(collection, 0, 0x74746366U, 4);
    writeBigEndian(collection, 4, 0x00010000U, 4);
    writeBigEndian(collection, 8, static_cast<std::uint32_t>(fonts.size()), 4);

    for (std::size_t index = 0; index < fonts.size(); ++index) {
        const std::size_t start = (collection.size() + 3) & ~std::size_t{3};
        collection.resize(start, 0);
        writeBigEndian(collection, 12 + 4 * index, static_cast<std::uint32_t>(start), 4);
        collection.insert(collection.end(), fonts[index].begin(), fonts[index].end());

        const std::uint32_t tables = readBigEndian(fonts[index], 4, 2);
        for (std::size_t record = 12; record < 12 + tables * 16; record += 16) {
            const std::uint32_t moved = readBigEndian(fonts[index], record + 8, 4) + static_cast<std::uint32_t>(start);
            writeBigEndian(collection, start + record + 8, moved, 4);
        }
    }

    return collection;
}

// The records stay sorted by tag, as readers search them, and every table moves by the size of the record added before it.
std::vector<std::uint8_t> FontCollection::addTable(std::span<const std::uint8_t> font, std::uint32_t tag, std::span<const std::uint8_t> data) {
    const std::uint32_t tables = readBigEndian(font, 4, 2);
    std::vector<std::array<std::uint32_t, 4>> records;
    for (std::size_t record = 12; record < 12 + tables * 16; record += 16) {
        records.push_back({readBigEndian(font, record, 4), readBigEndian(font, record + 4, 4), readBigEndian(font, record + 8, 4) + 16, readBigEndian(font, record + 12, 4)});
    }

    const std::size_t end = (font.size() + 16 + 3) & ~std::size_t{3};
    records.push_back({tag, 0, static_cast<std::uint32_t>(end), static_cast<std::uint32_t>(data.size())});
    std::ranges::sort(records);

    std::vector<std::uint8_t> added(end + ((data.size() + 3) & ~std::size_t{3}), 0);
    std::ranges::copy(data, added.begin() + static_cast<std::ptrdiff_t>(end));
    std::copy_n(font.begin(), 12, added.begin());
    std::copy(font.begin() + 12 + tables * 16, font.end(), added.begin() + 12 + (tables + 1) * 16);
    writeBigEndian(added, 4, tables + 1, 2);

    for (std::size_t index = 0; index < records.size(); ++index) {
        for (std::size_t field = 0; field < 4; ++field) {
            writeBigEndian(added, 12 + index * 16 + field * 4, records[index][field], 4);
        }
    }

    return added;
}

// The table holds one strike, whose offsets give every glyph but the one an empty range.
std::vector<std::uint8_t> FontCollection::addPicture(std::span<const std::uint8_t> font, std::uint32_t glyph, std::uint32_t glyphCount, std::span<const std::uint8_t> png, std::uint32_t pixelsPerEm) {
    constexpr std::size_t kStrike = 12;
    constexpr std::size_t kPictureHeader = 8;
    const std::size_t offsets = kStrike + 4;
    const std::size_t picture = offsets + (static_cast<std::size_t>(glyphCount) + 1) * 4;
    std::vector<std::uint8_t> table(picture + kPictureHeader + png.size(), 0);
    writeBigEndian(table, 0, 1, 2);
    writeBigEndian(table, 2, 1, 2);
    writeBigEndian(table, 4, 1, 4);
    writeBigEndian(table, 8, kStrike, 4);
    writeBigEndian(table, kStrike, pixelsPerEm, 2);
    writeBigEndian(table, kStrike + 2, 72, 2);
    for (std::uint32_t index = 0; index <= glyphCount; ++index) {
        writeBigEndian(table, offsets + static_cast<std::size_t>(index) * 4, static_cast<std::uint32_t>((index <= glyph ? picture : table.size()) - kStrike), 4);
    }

    writeBigEndian(table, picture + 4, 0x706E6720U, 4);
    std::ranges::copy(png, table.begin() + static_cast<std::ptrdiff_t>(picture + kPictureHeader));
    return addTable(font, 0x73626978U, table);
}

// The horizontal header holds the ascender, the descender and the line gap from its fifth byte, and the OS/2 table the typographic three from its 69th byte, followed by the Windows ascent and descent, which count down as positive numbers.
std::vector<std::uint8_t> FontCollection::setLineMetrics(std::span<const std::uint8_t> font, std::int16_t ascender, std::int16_t descender, std::int16_t lineGap) {
    std::vector<std::uint8_t> changed(font.begin(), font.end());
    const std::size_t header = findTable(font, 0x68686561U);
    const std::size_t metrics = findTable(font, 0x4F532F32U);
    for (const std::size_t table : {header + 4, metrics + 68}) {
        writeBigEndian(changed, table, static_cast<std::uint16_t>(ascender), 2);
        writeBigEndian(changed, table + 2, static_cast<std::uint16_t>(descender), 2);
        writeBigEndian(changed, table + 4, static_cast<std::uint16_t>(lineGap), 2);
    }

    writeBigEndian(changed, metrics + 74, static_cast<std::uint16_t>(ascender), 2);
    writeBigEndian(changed, metrics + 76, static_cast<std::uint16_t>(-descender), 2);
    return changed;
}

std::size_t FontCollection::findTable(std::span<const std::uint8_t> font, std::uint32_t tag) {
    const std::uint32_t tables = readBigEndian(font, 4, 2);
    for (std::size_t record = 12; record < 12 + tables * 16; record += 16) {
        if (readBigEndian(font, record, 4) == tag) {
            return readBigEndian(font, record + 8, 4);
        }
    }

    throw std::invalid_argument("The font has no table with the tag " + std::to_string(tag) + ".");
}

std::uint32_t FontCollection::readBigEndian(std::span<const std::uint8_t> bytes, std::size_t offset, std::size_t width) {
    std::uint32_t value = 0;
    for (std::size_t index = 0; index < width; ++index) {
        value = (value << 8U) | bytes[offset + index];
    }

    return value;
}

void FontCollection::writeBigEndian(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint32_t value, std::size_t width) {
    for (std::size_t index = 0; index < width; ++index) {
        bytes[offset + index] = static_cast<std::uint8_t>(value >> (8U * (width - 1 - index)));
    }
}

} // namespace haylen::test
