#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

#include "content/BytecodeCompiler.hpp"
#include "content/ReleaseInspector.hpp"
#include "content/ReleasePackage.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::content {

class ReleaseInspectorTest : public ::testing::Test {
  protected:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    static constexpr std::size_t kMegabyte = 1024 * 1024;

    [[nodiscard]] static Files makeFiles() {
        Files files;
        const auto text = [&files](const std::string& path, const std::string& content) { files.emplace(path, test::TestFiles::bytes(content)); };
        text("haylen.json", R"({"name": "Release Test", "identifier": "com.haylen.app.tests"})");
        text("source/main.lua", "loaded = true");
        text("content/data/config.json", R"({"level": 3})");
        text("content/data/removed.json", R"({"removed": true})");
        files.emplace("content/world/terrain.bin", test::TestFiles::randomBytes(6 * kMegabyte, 1));
        files.emplace("content/world/copy.bin", files.at("content/world/terrain.bin"));
        return files;
    }

    [[nodiscard]] tools::content::ReleaseInspector makeInspector() const {
        return {release.getKeys(), {release.getSigningKey().getVerifyingKey()}};
    }

    static void expectCode(haylen::content::Error::Code code, const std::function<void()>& action) {
        try {
            action();
            ADD_FAILURE() << "The action must fail.";
        } catch (const haylen::content::Error& error) {
            EXPECT_EQ(error.getCode(), code) << error.what();
        }
    }

    test::ReleaseFixture release{std::make_shared<lua::content::BytecodeCompiler>()};
};

TEST_F(ReleaseInspectorTest, ShowsTheFilesChunksAndShardsOfARelease) {
    const Files files = makeFiles();
    release.build(haylen::io::MemoryPackage("source", files));
    const tools::content::ReleaseInspector::Report report = makeInspector().inspect(release.getFolder());

    EXPECT_EQ(report.app.envelope.domain, haylen::content::Manifest::Domain::App);
    EXPECT_EQ(report.app.envelope.profile, test::ReleaseFixture::kProfile);
    ASSERT_EQ(report.app.files.size(), 2U);
    EXPECT_EQ(report.app.files.front().path, "haylen.json");
    ASSERT_EQ(report.content.files.size(), 4U);

    // The copy of the large file stores nothing, which the totals show as the saving of deduplication.
    const std::uint64_t large = files.at("content/world/terrain.bin").size();
    EXPECT_EQ(tools::content::ReleaseInspector::getFileBytes(report.content) - tools::content::ReleaseInspector::getChunkBytes(report.content), large);
    EXPECT_LT(tools::content::ReleaseInspector::getStoredBytes(report.content), 2 * large);
    const tools::content::ReleaseInspector::File& terrain = report.content.files.back();
    EXPECT_EQ(terrain.path, "content/world/terrain.bin");
    ASSERT_GT(terrain.chunks.size(), 1U);
    EXPECT_EQ(terrain.chunks.back().offset + terrain.chunks.back().plainSize, large);
}

TEST_F(ReleaseInspectorTest, ComparesTwoReleases) {
    Files files = makeFiles();
    release.build(haylen::io::MemoryPackage("source", files));
    const tools::content::ReleaseInspector::Report before = makeInspector().inspect(release.getFolder());

    files["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 4})");
    files.erase("content/data/removed.json");
    files["content/data/added.json"] = test::TestFiles::bytes(R"({"added": true})");
    release.build(haylen::io::MemoryPackage("source", files));
    const tools::content::ReleaseInspector::Report after = makeInspector().inspect(release.getFolder());

    const tools::content::ReleaseInspector::Difference content = tools::content::ReleaseInspector::compare(before.content, after.content);
    EXPECT_EQ(content.newChunks, 2U);
    EXPECT_EQ(content.removedChunks, 2U);
    EXPECT_EQ(content.addedFiles, std::vector<std::string>{"content/data/added.json"});
    EXPECT_EQ(content.changedFiles, std::vector<std::string>{"content/data/config.json"});
    EXPECT_EQ(content.removedFiles, std::vector<std::string>{"content/data/removed.json"});
    ASSERT_EQ(content.newShards.size(), 1U);
    EXPECT_LT(content.downloadBytes, 1024U) << "An app downloads only the records of the new chunks.";

    const tools::content::ReleaseInspector::Difference app = tools::content::ReleaseInspector::compare(before.app, after.app);
    EXPECT_EQ(app.newChunks, 0U);
    EXPECT_TRUE(app.newShards.empty());
}

// A file whose delivery changes downloads at another time, which the comparison names even when the file kept its chunks.
TEST_F(ReleaseInspectorTest, NamesTheFilesWhoseDeliveryChanged) {
    Files files = makeFiles();
    release.build(haylen::io::MemoryPackage("source", files));
    const tools::content::ReleaseInspector::Report before = makeInspector().inspect(release.getFolder());

    files["haylen.json"] = test::TestFiles::bytes(R"({"name": "Release Test", "identifier": "com.haylen.app.tests", "content": {"delivery": [{"match": "world/**", "mode": "onDemand"}]}})");
    release.build(haylen::io::MemoryPackage("source", files));
    const tools::content::ReleaseInspector::Report after = makeInspector().inspect(release.getFolder());

    const tools::content::ReleaseInspector::Difference content = tools::content::ReleaseInspector::compare(before.content, after.content);
    EXPECT_TRUE(content.changedFiles.empty());
    ASSERT_EQ(content.redeliveredFiles.size(), 2U);
    EXPECT_EQ(content.redeliveredFiles.front().path, "content/world/copy.bin");
    EXPECT_EQ(content.redeliveredFiles.front().before, haylen::content::Delivery::Required);
    EXPECT_EQ(content.redeliveredFiles.front().after, haylen::content::Delivery::OnDemand);
}

TEST_F(ReleaseInspectorTest, DeliversTheFilesOfAPreloadGroupThatARuleNames) {
    Files files = makeFiles();
    files["haylen.json"] = test::TestFiles::bytes(R"({"name": "Release Test", "identifier": "com.haylen.app.tests", "content": {"groups": "groups.json", "delivery": [{"group": "world", "mode": "onDemand"}]}})");
    files["content/groups.json"] = test::TestFiles::bytes(R"({"groups": {"world": ["world/"]}})");
    release.build(haylen::io::MemoryPackage("source", files));
    const tools::content::ReleaseInspector::Report report = makeInspector().inspect(release.getFolder());

    for (const tools::content::ReleaseInspector::File& file : report.content.files) {
        EXPECT_EQ(file.delivery, file.path.starts_with("content/world/") ? haylen::content::Delivery::OnDemand : haylen::content::Delivery::Required) << file.path;
    }
}

TEST_F(ReleaseInspectorTest, VerifiesEveryByteOfARelease) {
    release.build(haylen::io::MemoryPackage("source", makeFiles()));
    const tools::content::ReleaseInspector inspector = makeInspector();
    const tools::content::ReleaseInspector::Verification verification = inspector.verify(release.getFolder());
    EXPECT_EQ(verification.files, 6U);
    EXPECT_EQ(verification.shards, 2U);

    // A file the manifests do not name never belongs in a release.
    const std::filesystem::path stray = release.getFolder() / "main.lua";
    test::TestFiles::write(stray, "loaded = true");
    EXPECT_THROW(static_cast<void>(inspector.verify(release.getFolder())), std::runtime_error);
    ASSERT_TRUE(std::filesystem::remove(stray));

    const std::vector<haylen::content::ShardReference> shards = inspector.inspect(release.getFolder()).content.envelope.shards;
    ASSERT_FALSE(shards.empty());
    const haylen::content::ShardReference shard = shards.front();
    test::TestFiles::damage(release.getFolder() / shard.getFileName(), shard.fileSize / 2);
    expectCode(haylen::content::Error::Code::CorruptHeader, [&] { static_cast<void>(inspector.verify(release.getFolder())); });

    ASSERT_TRUE(std::filesystem::remove(release.getFolder() / shard.getFileName()));
    expectCode(haylen::content::Error::Code::MissingShard, [&] { static_cast<void>(inspector.verify(release.getFolder())); });

    // Each manifest must be the one of its domain.
    std::filesystem::copy_file(release.getFolder() / haylen::content::ReleasePackage::kAppManifestFile, release.getFolder() / haylen::content::ReleasePackage::kContentManifestFile, std::filesystem::copy_options::overwrite_existing);
    expectCode(haylen::content::Error::Code::CorruptManifest, [&] { static_cast<void>(inspector.inspect(release.getFolder())); });
    ASSERT_TRUE(std::filesystem::remove(release.getFolder() / haylen::content::ReleasePackage::kAppManifestFile));

    try {
        static_cast<void>(inspector.inspect(release.getFolder()));
        FAIL() << "A folder without its manifests is no release.";
    } catch (const std::runtime_error& error) {
        EXPECT_EQ(std::string(error.what()), "The release folder \"" + release.getFolder().generic_string() + "\" has no \"app.hmanifest\".");
    }
}

TEST_F(ReleaseInspectorTest, CountsAShardThatBothDomainsNameOnce) {
    // Content files with the bytes and the order of the files of the app domain seal into the same records, so both domains write one shard file.
    const std::string config = R"({"name": "Release Test", "identifier": "com.haylen.app.tests"})";
    const std::vector<std::uint8_t> module = lua::content::BytecodeCompiler().compile("loaded = true", "source/main.lua");
    release.build({{"haylen.json", config}, {"source/main.lua", "loaded = true"}, {"content/a.json", config}, {"content/b.bin", std::string(module.begin(), module.end())}});
    const tools::content::ReleaseInspector::Report report = makeInspector().inspect(release.getFolder());
    ASSERT_EQ(report.app.envelope.shards, report.content.envelope.shards);

    const tools::content::ReleaseInspector::Verification verification = makeInspector().verify(release.getFolder());
    EXPECT_EQ(verification.shards, 1U);
    EXPECT_EQ(verification.files, 4U);
}

} // namespace haylen::lua::content
