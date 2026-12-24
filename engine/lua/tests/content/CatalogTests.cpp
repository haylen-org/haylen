#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "content/format/Catalog.hpp"
#include "content/format/CatalogWriter.hpp"
#include "haylen/content/Error.hpp"
#include "support/CatalogFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::content {

class ContentCatalogTest : public ::testing::Test {
  protected:
    [[nodiscard]] static haylen::content::Catalog::Chunk makeChunk(std::uint8_t id, std::uint64_t size, std::uint32_t shard = 0) {
        const std::vector<std::uint8_t> seed{id};
        return {.storedId = haylen::content::Digest::of(seed), .contentId = haylen::content::Digest::of(test::TestFiles::bytes("content " + std::to_string(id))), .plainSize = size, .encodedSize = size, .shard = shard};
    }

    // A catalog of a few files over shared chunks, some of them in a second shard.
    [[nodiscard]] static std::vector<std::uint8_t> makeBytes() {
        haylen::content::CatalogWriter writer;
        const haylen::content::Catalog::Chunk first = makeChunk(1, 1000);
        const haylen::content::Catalog::Chunk second = makeChunk(2, 500, 1);
        const haylen::content::Catalog::Chunk third = makeChunk(3, 1);
        writer.addChunk(first);
        writer.addChunk(second);
        writer.addChunk(third);
        writer.addFile("content/maps/island.tmj", haylen::content::Delivery::Required, std::vector{first.storedId, second.storedId, first.storedId});
        writer.addFile("content/maps/cave.tmj", haylen::content::Delivery::OnDemand, std::vector{third.storedId});
        writer.addFile("content/maps-extra/a.png", haylen::content::Delivery::Prefetch, std::vector{second.storedId});
        writer.addFile("content/empty.txt", haylen::content::Delivery::Required, {});
        writer.addFile("content/maps/tiles/grass.png", haylen::content::Delivery::Required, std::vector{third.storedId});
        return writer.write();
    }

    static void expectCorrupt(std::vector<std::uint8_t> bytes, std::uint64_t shardCount = 2) {
        try {
            const haylen::content::Catalog catalog = haylen::content::Catalog::parse(std::move(bytes), shardCount);
            ADD_FAILURE() << "The catalog must be rejected.";
        } catch (const haylen::content::Error& error) {
            EXPECT_TRUE(error.getCode() == haylen::content::Error::Code::CorruptCatalog || error.getCode() == haylen::content::Error::Code::UnsupportedFormat || error.getCode() == haylen::content::Error::Code::UnsupportedVersion) << error.what();
        }
    }

    [[nodiscard]] static std::vector<std::string> listFolder(const haylen::content::Catalog& catalog, std::string_view folder) {
        std::vector<std::string> found;
        const auto [first, last] = catalog.findFolder(folder);
        for (std::uint64_t index = first; index < last; ++index) {
            found.emplace_back(catalog.getFile(index).path);
        }

        return found;
    }

    static void setU64(std::vector<std::uint8_t>& bytes, std::size_t offset, std::uint64_t value) {
        for (std::size_t index = 0; index < 8; ++index) {
            bytes[offset + index] = static_cast<std::uint8_t>(value >> (8 * index));
        }
    }
};

TEST_F(ContentCatalogTest, ReadsBackWhatItWrote) {
    const haylen::content::Catalog catalog = haylen::content::Catalog::parse(makeBytes(), 2);
    EXPECT_EQ(catalog.getFileCount(), 5U);
    EXPECT_EQ(catalog.getChunkCount(), 3U);
    EXPECT_EQ(catalog.getPartCount(), 6U);
    EXPECT_EQ(makeBytes(), makeBytes()) << "A catalog always has the same bytes for the same files.";

    const haylen::content::Catalog::File island = test::CatalogFiles::find(catalog, "content/maps/island.tmj");
    EXPECT_EQ(island.path, "content/maps/island.tmj");
    EXPECT_EQ(island.size, 2500U);
    EXPECT_EQ(island.partCount, 3U);
    EXPECT_EQ(island.delivery, haylen::content::Delivery::Required);
    EXPECT_EQ(catalog.getPart(island.firstPart + 2).offset, 1500U);
    EXPECT_EQ(catalog.getChunk(catalog.getPart(island.firstPart + 1).chunk).shard, 1U);
    EXPECT_EQ(test::CatalogFiles::find(catalog, "content/maps/cave.tmj").delivery, haylen::content::Delivery::OnDemand);
    EXPECT_EQ(test::CatalogFiles::find(catalog, "content/empty.txt").size, 0U);
}

TEST_F(ContentCatalogTest, KeepsTheKindOfEveryFile) {
    haylen::content::CatalogWriter writer;
    const haylen::content::Catalog::Chunk chunk = makeChunk(1, 10);
    writer.addChunk(chunk);
    writer.addFile("source/main.lua", haylen::content::Delivery::Required, std::vector{chunk.storedId}, haylen::content::Catalog::Kind::ModuleBytecode);
    writer.addFile("source/notes.txt", haylen::content::Delivery::Required, std::vector{chunk.storedId});
    std::vector<std::uint8_t> bytes = writer.write();

    const haylen::content::Catalog catalog = haylen::content::Catalog::parse(bytes, 1);
    EXPECT_EQ(catalog.getFile(0).kind, haylen::content::Catalog::Kind::ModuleBytecode);
    EXPECT_EQ(catalog.getFile(1).kind, haylen::content::Catalog::Kind::File);

    // The kind of the first file lies at byte 12 of its row, right after the header, and no kind follows compiled code.
    bytes[haylen::content::Catalog::kHeaderSize + 12] = static_cast<std::uint8_t>(haylen::content::Catalog::Kind::CompiledCode) + 1;
    expectCorrupt(bytes, 1);
}

TEST_F(ContentCatalogTest, FindsFilesAndFolders) {
    const haylen::content::Catalog catalog = haylen::content::Catalog::parse(makeBytes(), 2);
    EXPECT_FALSE(catalog.findFile("content/maps").has_value());
    EXPECT_FALSE(catalog.findFile("content/maps/island").has_value());
    EXPECT_FALSE(catalog.findFile("content/zzz").has_value());

    EXPECT_EQ(listFolder(catalog, "content/maps"), (std::vector<std::string>{"content/maps/cave.tmj", "content/maps/island.tmj", "content/maps/tiles/grass.png"})) << "A folder never includes a sibling that shares its prefix.";
    EXPECT_EQ(listFolder(catalog, "content/maps/tiles"), (std::vector<std::string>{"content/maps/tiles/grass.png"}));
    EXPECT_TRUE(listFolder(catalog, "content/map").empty());
    EXPECT_EQ(listFolder(catalog, "").size(), 5U);
    EXPECT_TRUE(listFolder(catalog, "content/maps/island.tmj").empty());
}

TEST_F(ContentCatalogTest, FindsThePartThatHoldsAnOffset) {
    const haylen::content::Catalog catalog = haylen::content::Catalog::parse(makeBytes(), 2);
    const haylen::content::Catalog::File island = test::CatalogFiles::find(catalog, "content/maps/island.tmj");
    EXPECT_EQ(catalog.findPart(island, 0), island.firstPart);
    EXPECT_EQ(catalog.findPart(island, 999), island.firstPart);
    EXPECT_EQ(catalog.findPart(island, 1000), island.firstPart + 1);
    EXPECT_EQ(catalog.findPart(island, 1499), island.firstPart + 1);
    EXPECT_EQ(catalog.findPart(island, 2499), island.firstPart + 2);
}

TEST_F(ContentCatalogTest, DescribesFilesLargerThanFourGigabytes) {
    // One chunk of the largest size repeats to make a file of 300 GiB, which the catalog describes in a few megabytes.
    const haylen::content::Catalog::Chunk chunk = makeChunk(1, 4 * 1024 * 1024);
    const std::uint64_t count = (std::uint64_t{300} << 30) / chunk.plainSize;
    haylen::content::CatalogWriter writer;
    writer.addChunk(chunk);
    writer.addFile("content/world.bin", haylen::content::Delivery::Required, std::vector<haylen::content::Digest>(static_cast<std::size_t>(count), chunk.storedId));
    const haylen::content::Catalog catalog = haylen::content::Catalog::parse(writer.write(), 1);

    const haylen::content::Catalog::File world = catalog.getFile(0);
    EXPECT_EQ(world.size, std::uint64_t{300} << 30);
    EXPECT_LT(catalog.getByteSize(), std::size_t{2} << 20);
    const std::uint64_t offset = (std::uint64_t{250} << 30) + 12345;
    const haylen::content::Catalog::Part part = catalog.getPart(catalog.findPart(world, offset));
    EXPECT_LE(part.offset, offset);
    EXPECT_GT(part.offset + chunk.plainSize, offset);
}

TEST_F(ContentCatalogTest, RejectsPathsThatAreNotNormalized) {
    for (const std::string& path : {std::string(""), std::string("/etc/passwd"), std::string("../secret"), std::string("content/../haylen.json"), std::string("content//a.png"), std::string("content/./a.png"), std::string("content/a.png/"), std::string("content\\a.png"), std::string("C:/a.png"), std::string("content/a\0b.png", 15), std::string("content/\x7F.png"), std::string("content/\xC0\xAF.png"), std::string("content/\xFF.png"), std::string(haylen::content::Catalog::kMaximumPathLength + 1, 'a')}) {
        EXPECT_FALSE(haylen::content::Catalog::isValidPath(path)) << path;
    }

    for (const std::string& path : {std::string("haylen.json"), std::string("content/maps/island.tmj"), std::string("content/ação/naïve €.png"), std::string(haylen::content::Catalog::kMaximumPathLength, 'a')}) {
        EXPECT_TRUE(haylen::content::Catalog::isValidPath(path)) << path;
    }

    haylen::content::CatalogWriter writer;
    const haylen::content::Catalog::Chunk chunk = makeChunk(1, 10);
    writer.addChunk(chunk);
    EXPECT_THROW(writer.addFile("content/../escape", haylen::content::Delivery::Required, {}), std::invalid_argument);
    EXPECT_THROW(writer.addFile("content/a", haylen::content::Delivery::Required, std::vector{makeChunk(2, 10).storedId}), std::invalid_argument);
    writer.addFile("content/a", haylen::content::Delivery::Required, {});
    EXPECT_THROW(writer.addFile("content/a", haylen::content::Delivery::Required, {}), std::invalid_argument);
}

TEST_F(ContentCatalogTest, RejectsDamagedCatalogs) {
    const std::vector<std::uint8_t> bytes = makeBytes();

    // Every truncation and every flipped byte either fails the checks or leaves a catalog that still reads consistently.
    for (std::size_t size = 0; size < bytes.size(); ++size) {
        expectCorrupt(std::vector<std::uint8_t>(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(size)));
    }

    for (std::size_t index = 0; index < bytes.size(); ++index) {
        std::vector<std::uint8_t> changed = bytes;
        changed[index] ^= 0x80;
        try {
            const haylen::content::Catalog catalog = haylen::content::Catalog::parse(std::move(changed), 2);
            for (std::uint64_t file = 0; file < catalog.getFileCount(); ++file) {
                EXPECT_TRUE(haylen::content::Catalog::isValidPath(catalog.getFile(file).path));
            }
        } catch (const haylen::content::Error&) {}
    }

    std::vector<std::uint8_t> huge = bytes;
    setU64(huge, 8, std::uint64_t{1} << 62);
    expectCorrupt(huge);
    std::vector<std::uint8_t> wrapping = bytes;
    setU64(wrapping, 16, ~std::uint64_t{0} / 88 + 1);
    expectCorrupt(wrapping);
    expectCorrupt(bytes, 1);
}

TEST_F(ContentCatalogTest, RejectsUnsortedAndRepeatedEntries) {
    std::vector<std::uint8_t> swapped = makeBytes();
    std::swap_ranges(swapped.begin() + 64, swapped.begin() + 64 + haylen::content::Catalog::kFileSize, swapped.begin() + 64 + haylen::content::Catalog::kFileSize);
    expectCorrupt(swapped);

    std::vector<std::uint8_t> repeated = makeBytes();
    std::copy_n(repeated.begin() + 64, haylen::content::Catalog::kFileSize, repeated.begin() + 64 + haylen::content::Catalog::kFileSize);
    expectCorrupt(repeated);
}

} // namespace haylen::lua::content
