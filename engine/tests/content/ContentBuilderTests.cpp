#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "content/ContentBuilder.hpp"
#include "content/crypto/KeyRing.hpp"
#include "content/format/Catalog.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "support/CatalogFiles.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

class ContentBuilderTest : public ::testing::Test {
  protected:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    static constexpr std::size_t kMegabyte = 1024 * 1024;

    ContentBuilderTest() {
        keyId = keys.add(test::ReleaseFixture::makeKey(1));
    }

    // A release of a large file, which splits into many chunks, and of many small files, which stay one chunk each.
    [[nodiscard]] static Files makeFiles(std::size_t megabytes = 3) {
        Files files{{"content/world/terrain.bin", test::TestFiles::randomBytes(megabytes * kMegabyte, 1)}};
        for (int index = 0; index < 20; ++index) {
            files.emplace("content/data/item" + std::to_string(index) + ".json", test::TestFiles::bytes("{\"item\": " + std::to_string(index) + ", \"name\": \"Item number " + std::to_string(index) + "\"}"));
        }

        return files;
    }

    [[nodiscard]] ContentBuilder::Result build(const std::filesystem::path& folder, const Files& files, const ContentBuilder::Result* previous = nullptr, std::uint64_t target = ContentBuilder::kDefaultShardTarget) const {
        ContentBuilder builder(folder, keys.get(keyId), target);
        if (previous != nullptr) {
            const Catalog catalog = Catalog::parse(previous->catalog, previous->shards.size());
            builder.reuse(catalog, previous->shards, std::vector<bool>(previous->shards.size(), true));
        }

        std::vector<ContentBuilder::Input> inputs;
        for (const auto& [path, bytes] : files) {
            inputs.push_back({.path = path});
        }

        return builder.build(io::MemoryPackage("source", files), std::move(inputs));
    }

    KeyRing keys;
    Digest keyId;
    test::TemporaryDirectory directory;
};

TEST_F(ContentBuilderTest, KeepsTheFilesOfEachDeliveryInShardsOfTheirOwn) {
    const Files files = {{"content/a.json", test::TestFiles::bytes("required")}, {"content/b.json", test::TestFiles::bytes("on demand")}, {"content/c.json", test::TestFiles::bytes("prefetched")}, {"content/d.json", test::TestFiles::bytes("required too")}};
    ContentBuilder builder(directory.getPath(), keys.get(keyId));
    const ContentBuilder::Result result = builder.build(io::MemoryPackage("source", files), {{.path = "content/b.json", .delivery = Delivery::OnDemand}, {.path = "content/d.json"}, {.path = "content/c.json", .delivery = Delivery::Prefetch}, {.path = "content/a.json"}});

    ASSERT_EQ(result.shards.size(), 3U);
    const Catalog catalog = Catalog::parse(result.catalog, result.shards.size());
    const auto shardOf = [&catalog](std::string_view path) { return catalog.getChunk(catalog.getPart(test::CatalogFiles::find(catalog, path).firstPart).chunk).shard; };
    EXPECT_EQ(shardOf("content/a.json"), 0U);
    EXPECT_EQ(shardOf("content/d.json"), 0U);
    EXPECT_EQ(shardOf("content/c.json"), 1U);
    EXPECT_EQ(shardOf("content/b.json"), 2U);
    EXPECT_EQ(test::CatalogFiles::find(catalog, "content/b.json").delivery, Delivery::OnDemand);
}

TEST_F(ContentBuilderTest, BuildsTheSameBytesInEveryCleanBuildWhateverTheOrderOfItsInputs) {
    const Files files = makeFiles();
    const ContentBuilder::Result ordered = build(directory.getPath() / "ordered", files);

    ContentBuilder builder(directory.getPath() / "reversed", keys.get(keyId));
    std::vector<ContentBuilder::Input> inputs;
    for (const auto& [path, bytes] : files) {
        inputs.insert(inputs.begin(), {.path = path});
    }

    const ContentBuilder::Result reversed = builder.build(io::MemoryPackage("source", files), std::move(inputs));
    EXPECT_EQ(reversed.catalog, ordered.catalog);
    ASSERT_EQ(reversed.shards, ordered.shards);
    for (const ShardReference& shard : ordered.shards) {
        EXPECT_EQ(test::TestFiles::read(directory.getPath() / "ordered" / shard.getFileName()), test::TestFiles::read(directory.getPath() / "reversed" / shard.getFileName()));
    }

    EXPECT_GE(ordered.statistics.newChunks, 22U) << "The large file splits into several chunks.";
    EXPECT_THROW(static_cast<void>(ContentBuilder(directory.getPath() / "twice", keys.get(keyId)).build(io::MemoryPackage("source", files), {{.path = "content/data/item1.json"}, {.path = "content/data/item1.json"}})), std::invalid_argument);
}

TEST_F(ContentBuilderTest, StoresOnlyTheChunksAnUpdateChanged) {
    Files files = makeFiles();
    const ContentBuilder::Result base = build(directory.getPath(), files);
    std::map<std::string, std::vector<std::uint8_t>> before;
    for (const ShardReference& shard : base.shards) {
        before.emplace(shard.getFileName(), test::TestFiles::read(directory.getPath() / shard.getFileName()));
    }

    // One small region of the large file and one small file change.
    std::fill_n(files["content/world/terrain.bin"].begin() + 2 * kMegabyte, 64, std::uint8_t{7});
    files["content/data/item3.json"] = test::TestFiles::bytes("{\"item\": 3, \"name\": \"Renamed\"}");
    const ContentBuilder::Result patch = build(directory.getPath(), files, &base);

    EXPECT_LE(patch.statistics.newChunks, 3U);
    EXPECT_LT(patch.statistics.newBytes, 2 * kMegabyte);
    EXPECT_GE(patch.statistics.reusedChunks, base.statistics.newChunks - 3);
    ASSERT_EQ(patch.shards.size(), base.shards.size() + 1);
    EXPECT_TRUE(std::equal(base.shards.begin(), base.shards.end(), patch.shards.begin())) << "The update references the old shards as they are.";

    for (const auto& [name, bytes] : before) {
        EXPECT_EQ(test::TestFiles::read(directory.getPath() / name), bytes) << "An update never rewrites an old shard.";
    }

    EXPECT_LT(patch.shards.back().fileSize, 2 * kMegabyte) << "The patch shard holds only the changed chunks.";
}

TEST_F(ContentBuilderTest, KeepsLaterChunksAfterAnInsertion) {
    Files files = makeFiles();
    const ContentBuilder::Result base = build(directory.getPath(), files);

    std::vector<std::uint8_t>& terrain = files["content/world/terrain.bin"];
    const std::vector<std::uint8_t> insertion = test::TestFiles::randomBytes(1000, 99);
    terrain.insert(terrain.begin() + 50000, insertion.begin(), insertion.end());
    const ContentBuilder::Result patch = build(directory.getPath(), files, &base);
    EXPECT_LE(patch.statistics.newChunks, 2U) << "Content-defined chunks find their old boundaries again after an insertion near the start.";
}

TEST_F(ContentBuilderTest, ReusesRenamedAndRepeatedFiles) {
    Files files = makeFiles();
    const ContentBuilder::Result base = build(directory.getPath(), files);

    files["content/world/renamed.bin"] = files["content/world/terrain.bin"];
    files.erase("content/world/terrain.bin");
    files["content/world/copy.bin"] = files["content/world/renamed.bin"];
    const ContentBuilder::Result patch = build(directory.getPath(), files, &base);
    EXPECT_EQ(patch.statistics.newChunks, 0U);
    EXPECT_EQ(patch.shards, base.shards);
}

TEST_F(ContentBuilderTest, DropsShardsThatNoFileUsesAnymore) {
    const ContentBuilder::Result base = build(directory.getPath(), {{"content/a.bin", test::TestFiles::randomBytes(1000, 1)}});
    const ContentBuilder::Result patch = build(directory.getPath(), {{"content/b.bin", test::TestFiles::randomBytes(1000, 2)}}, &base);
    ASSERT_EQ(patch.shards.size(), 1U);
    EXPECT_NE(patch.shards.front(), base.shards.front());
}

TEST_F(ContentBuilderTest, BuildsTheShardsOfALargerTargetAgainForASmallerOne) {
    // A shard larger than twice the target and one record was built for a larger target.
    const std::uint64_t target = 3 * kMegabyte / 4;
    const Files files = makeFiles(6);
    const ContentBuilder::Result whole = build(directory.getPath(), files);
    ASSERT_EQ(whole.shards.size(), 1U);

    const ContentBuilder::Result split = build(directory.getPath(), files, &whole, target);
    EXPECT_EQ(split.keptShards, 0U);
    EXPECT_EQ(split.statistics.droppedShards, 1U);

    EXPECT_GE(split.shards.size(), 4U);

    // The shards of the smaller target stay in the next build with that target.
    const ContentBuilder::Result next = build(directory.getPath(), files, &split, target);
    EXPECT_EQ(next.keptShards, split.shards.size());
    EXPECT_EQ(next.statistics.newChunks, 0U);
}

// A file of at most a sixteenth of the target that splits into chunks goes whole into the shard that its first chunk starts in, which passes its target for it, so an app that reads the file opens one shard.
TEST_F(ContentBuilderTest, KeepsASmallFileOfSeveralChunksInOneShard) {
    constexpr std::size_t kSmallFile = 5 * kMegabyte / 4;
    constexpr std::uint64_t kTarget = 16 * kSmallFile;
    // The large file leaves room in the shard for the small one without its end.
    const Files files{{"content/a.bin", test::TestFiles::randomBytes(kTarget - kSmallFile + kMegabyte / 16, 1)}, {"content/b.bin", test::TestFiles::randomBytes(kSmallFile, 2)}};
    const ContentBuilder::Result result = build(directory.getPath(), files, nullptr, kTarget);

    const Catalog catalog = Catalog::parse(result.catalog, result.shards.size());
    const Catalog::File small = test::CatalogFiles::find(catalog, "content/b.bin");
    ASSERT_GE(small.partCount, 2U);
    EXPECT_GT(result.shards.front().fileSize, kTarget);
    for (std::uint64_t part = 0; part < small.partCount; ++part) {
        EXPECT_EQ(catalog.getChunk(catalog.getPart(small.firstPart + part).chunk).shard, 0U);
    }
}

TEST_F(ContentBuilderTest, ClosesShardsNearTheirTarget) {
    // No chunk of these files is larger than the target, so every shard stays within it.
    const std::uint64_t target = 3 * kMegabyte / 2;
    const ContentBuilder::Result result = build(directory.getPath(), makeFiles(), nullptr, target);
    ASSERT_GE(result.shards.size(), 3U);
    for (const ShardReference& shard : result.shards) {
        EXPECT_LE(shard.fileSize, target);
    }
}

} // namespace haylen::content
