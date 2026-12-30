#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <vector>

#include "content/ChannelPublisher.hpp"
#include "content/PublicationLayout.hpp"
#include "content/ReleasePackage.hpp"
#include "content/format/ChannelDescriptor.hpp"
#include "content/format/Manifest.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "support/Failure.hpp"
#include "support/MarkingModuleCompiler.hpp"
#include "support/ReleaseFiles.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

class ChannelPublisherTest : public ::testing::Test {
  protected:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    ChannelPublisherTest() : signingKey(std::make_shared<const SigningKey>(test::ReleaseFixture::makeKey(101))), publisher(fixture.getKeys(), fixture.getContentKey()->getId(), signingKey) {}

    [[nodiscard]] static Files makeFiles(const std::string& level) {
        Files files;
        files.emplace("haylen.json", test::TestFiles::bytes(R"({"name": "Release Test", "identifier": "com.haylen.app.tests"})"));
        files.emplace("source/main.lua", test::TestFiles::bytes("loaded = true"));
        files.emplace("content/data/config.json", test::TestFiles::bytes(R"({"level": )" + level + "}"));
        files.emplace("content/world/terrain.bin", test::TestFiles::randomBytes(3 * 1024 * 1024, 1));
        return files;
    }

    tools::content::ChannelPublisher::Publication publish(const std::string& level) const {
        return publisher.publish(io::MemoryPackage("source", makeFiles(level)), tree.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "stable"});
    }

    // Ships a release of the app with shards of its own and publishes its content as the next generation, and returns the packs that the release names.
    std::vector<std::filesystem::path> ship(const std::string& level, std::uint64_t build) const {
        const std::filesystem::path folder = releases.getPath() / std::to_string(build);
        const io::MemoryPackage package("source", makeFiles(level));
        static_cast<void>(fixture.makeBuilder().build(package, fixture.getCompiler(), folder, std::nullopt, {.profile = "desktop", .appBuild = build}));
        static_cast<void>(publisher.publish(package, tree.getPath(), {.profile = "desktop", .appBuild = build, .channel = "stable", .release = folder}));

        const VerifyingKey trusted = signingKey->getVerifyingKey();
        const Manifest shipped = Manifest::read(test::TestFiles::read(folder / ReleasePackage::kContentManifestFile), std::span(&trusted, 1));
        std::vector<std::filesystem::path> packs;
        for (const ShardReference& shard : shipped.getEnvelope().shards) {
            packs.push_back(tree.getPath() / PublicationLayout::getPackPath(shard));
        }

        return packs;
    }

    [[nodiscard]] static bool areThere(const std::vector<std::filesystem::path>& files) {
        return !files.empty() && std::ranges::all_of(files, [](const std::filesystem::path& file) { return std::filesystem::exists(file); });
    }

    [[nodiscard]] ChannelDescriptor readChannel() const {
        const std::vector<std::uint8_t> bytes = test::TestFiles::read(tree.getPath() / PublicationLayout::kChannelsFolder / "stable.hchannel");
        const VerifyingKey trusted = signingKey->getVerifyingKey();
        return ChannelDescriptor::read(bytes, std::span(&trusted, 1));
    }

    static void expectError(Error::Code code, const std::string& message, const std::function<void()>& action) {
        try {
            action();
            ADD_FAILURE() << "The action must fail with \"" << message << "\"";
        } catch (const Error& error) {
            EXPECT_EQ(error.getCode(), code);
            EXPECT_EQ(std::string(error.what()), message);
        }
    }

    test::ReleaseFixture fixture{std::make_shared<test::MarkingModuleCompiler>()};
    test::TemporaryDirectory tree;
    test::TemporaryDirectory releases;
    std::shared_ptr<const SigningKey> signingKey;
    tools::content::ChannelPublisher publisher;
};

TEST_F(ChannelPublisherTest, PublishesGenerationsThatOnlyAddFiles) {
    const tools::content::ChannelPublisher::Publication first = publish("3");
    EXPECT_EQ(first.generation, 1U);
    ASSERT_EQ(first.newPacks.size(), 1U);
    const auto before = test::ReleaseFiles::read(tree.getPath());

    const tools::content::ChannelPublisher::Publication second = publish("4");
    EXPECT_EQ(second.generation, 2U);
    EXPECT_EQ(second.statistics.newChunks, 1U);
    ASSERT_EQ(second.newPacks.size(), 1U);
    EXPECT_LT(second.newPacks.front().fileSize, 4096U) << "The new pack holds only the changed chunk.";

    // Every earlier file stays as it was, apart from the pointer of the channel, and no name tells what a file holds.
    const auto after = test::ReleaseFiles::read(tree.getPath());
    for (const auto& [path, bytes] : before) {
        if (path != "channels/stable.hchannel") {
            EXPECT_EQ(after.at(path), bytes) << path;
        }
    }

    EXPECT_EQ(after.size(), before.size() + 2);

    for (const auto& [path, bytes] : after) {
        EXPECT_TRUE(path.starts_with("channels/") || path.starts_with("manifests/") || path.starts_with("packs/")) << path;
        EXPECT_EQ(path.find("config"), std::string::npos) << path;
    }

    const ChannelDescriptor channel = readChannel();
    EXPECT_EQ(channel.generation, 2U);
    EXPECT_EQ(channel.manifest, second.manifest);
    EXPECT_FALSE(channel.offersUpdate(2, second.manifest));
    EXPECT_TRUE(channel.offersUpdate(1, first.manifest));
}

// The release of a later build holds its new files in a shard of its own, which no generation of the channel names, and the assets that it leaves behind come from there.
TEST_F(ChannelPublisherTest, PublishesTheShardsOfALaterReleaseThatTheChannelLacks) {
    fixture.build(io::MemoryPackage("source", makeFiles("3")));
    static_cast<void>(publish("3"));
    static_cast<void>(publish("4"));

    Files later = makeFiles("4");
    later["content/world/map.bin"] = test::TestFiles::randomBytes(64 * 1024, 2);
    fixture.build(io::MemoryPackage("source", later));
    static_cast<void>(publisher.publish(io::MemoryPackage("source", later), tree.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "stable", .release = fixture.getFolder()}));

    const VerifyingKey trusted = signingKey->getVerifyingKey();
    const Manifest shipped = Manifest::read(test::TestFiles::read(fixture.getFolder() / ReleasePackage::kContentManifestFile), std::span(&trusted, 1));
    for (const ShardReference& shard : shipped.getEnvelope().shards) {
        EXPECT_TRUE(std::filesystem::exists(tree.getPath() / PublicationLayout::getPackPath(shard))) << shard.getFileName();
    }
}

TEST_F(ChannelPublisherTest, LeavesTheChannelAsItWasWhenAPublishFails) {
    static_cast<void>(publish("3"));
    const ChannelDescriptor before = readChannel();

    // A file under the name of the next pack with other bytes stops the publish, since a published file never changes. A copy of the tree tells the name of that pack.
    const test::TemporaryDirectory copy;
    std::filesystem::copy(tree.getPath(), copy.getPath(), std::filesystem::copy_options::recursive);
    const tools::content::ChannelPublisher::Publication probe = publisher.publish(io::MemoryPackage("source", makeFiles("4")), copy.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "stable"});
    ASSERT_FALSE(probe.newPacks.empty());
    const std::filesystem::path taken = tree.getPath() / PublicationLayout::getPackPath(probe.newPacks.front());
    std::filesystem::create_directories(taken.parent_path());
    test::TestFiles::write(taken, "other bytes");

    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(publish("4")); }), "The tree already holds \"" + taken.generic_string() + "\" with other bytes, and a published file never changes. Restore the file, or publish into a new tree.");
    const ChannelDescriptor after = readChannel();
    EXPECT_EQ(after.generation, before.generation);
    EXPECT_EQ(after.manifest, before.manifest);
}

TEST_F(ChannelPublisherTest, VerifiesThePacksItKeepsBeforeTheChannelMoves) {
    const tools::content::ChannelPublisher::Publication first = publish("3");
    ASSERT_EQ(first.newPacks.size(), 1U);
    const ShardReference kept = first.newPacks.front();
    const std::filesystem::path keptFile = tree.getPath() / PublicationLayout::getPackPath(kept);

    // The next generation keeps the pack of the large file, so a damaged copy of it in the tree stops the publish.
    test::TestFiles::damage(keptFile, kept.fileSize / 2);
    expectError(Error::Code::CorruptHeader, "The pack \"" + kept.getFileName() + "\" in \"" + keptFile.parent_path().generic_string() + "\" is not the file its manifest signs.", [&] { static_cast<void>(publish("4")); });
    EXPECT_EQ(readChannel().generation, 1U);

    // A publish that failed after it placed its new pack and manifest accepts them the next time, since they hold the same bytes, and a kept pack that is gone stops it as well.
    ASSERT_TRUE(std::filesystem::remove(keptFile));
    expectError(Error::Code::MissingShard, "The tree has no pack \"" + kept.getFileName() + "\", which its manifest names.", [&] { static_cast<void>(publish("4")); });
    EXPECT_EQ(readChannel().generation, 1U);
}

TEST_F(ChannelPublisherTest, RefusesTreesWhosePointersAndManifestsDisagree) {
    const tools::content::ChannelPublisher::Publication first = publish("3");
    const tools::content::ChannelPublisher::Publication second = publish("4");
    const std::filesystem::path channels = tree.getPath() / PublicationLayout::kChannelsFolder;
    const std::filesystem::path current = tree.getPath() / PublicationLayout::getManifestPath(second.manifest);

    std::filesystem::copy_file(channels / "stable.hchannel", channels / "beta.hchannel");
    expectError(Error::Code::CorruptManifest, "The pointer of the channel \"beta\" names the channel \"stable\".", [&] { static_cast<void>(publisher.publish(io::MemoryPackage("source", makeFiles("5")), tree.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "beta"})); });
    ASSERT_TRUE(std::filesystem::remove(channels / "beta.hchannel"));

    const std::filesystem::path saved = tree.getPath() / "saved.hmanifest";
    std::filesystem::rename(current, saved);
    std::filesystem::copy_file(tree.getPath() / PublicationLayout::getManifestPath(first.manifest), current);
    expectError(Error::Code::CorruptManifest, "The file of the manifest \"" + second.manifest.toHex() + "\" holds another manifest.", [&] { static_cast<void>(publish("5")); });

    ASSERT_TRUE(std::filesystem::remove(current));
    expectError(Error::Code::MissingManifest, "The tree has no manifest \"" + second.manifest.toHex() + "\", which a channel names.", [&] { static_cast<void>(publish("5")); });
    expectError(Error::Code::MissingManifest, "The tree has no manifest \"" + second.manifest.toHex() + "\", which a channel names.", [&] { static_cast<void>(publisher.compact(tree.getPath(), 1)); });

    std::filesystem::rename(saved, current);
    EXPECT_EQ(publish("5").generation, 3U);
}

// No app reads the files of two versions, so the tree of the installed apps stays as it is and the release that ships next comes from this version.
TEST_F(ChannelPublisherTest, RefusesWhatAnotherVersionMade) {
    const std::filesystem::path release = releases.getPath() / "old";
    static_cast<void>(fixture.makeBuilder().build(io::MemoryPackage("source", makeFiles("3")), fixture.getCompiler(), release, std::nullopt, {.profile = "desktop", .appBuild = 7}));
    test::ReleaseFiles::setAnotherVersion(release / ReleasePackage::kContentManifestFile);
    expectError(Error::Code::UnsupportedVersion, "Another version of Haylen made the release in \"" + release.generic_string() + "\", and an app that ships with it cannot read what this version publishes. Build the release again with \"haylen app build\" and \"--config Release\" before you publish its content.", [&] { static_cast<void>(publisher.publish(io::MemoryPackage("source", makeFiles("3")), tree.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "stable", .release = release})); });

    test::ReleaseFiles::setAnotherVersion(tree.getPath() / PublicationLayout::getManifestPath(publish("3").manifest));
    const auto before = test::ReleaseFiles::read(tree.getPath());
    const std::string message = "Another version of Haylen published the tree \"" + tree.getPath().generic_string() + "\", and its apps cannot read what this version writes. Publish into a new tree, and keep this one online for those apps.";
    expectError(Error::Code::UnsupportedVersion, message, [&] { static_cast<void>(publish("4")); });
    expectError(Error::Code::UnsupportedVersion, message, [&] { static_cast<void>(publisher.compact(tree.getPath(), 1)); });
    EXPECT_EQ(test::ReleaseFiles::read(tree.getPath()), before);
}

TEST_F(ChannelPublisherTest, CompactsWhatNoChannelReaches) {
    static_cast<void>(publish("3"));
    static_cast<void>(publish("4"));
    const tools::content::ChannelPublisher::Publication last = publish("5");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(publisher.compact(tree.getPath(), 0)); }), "A compaction keeps at least the current generation of every channel.");
    const test::TemporaryDirectory empty;
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(publisher.compact(empty.getPath(), 1)); }), "The folder \"" + empty.getPath().generic_string() + "\" is not a publication tree, because it has no \"" + std::string(PublicationLayout::kChannelsFolder) + "\" folder.");
    std::filesystem::create_directories(empty.getPath() / PublicationLayout::kChannelsFolder);
    const tools::content::ChannelPublisher::Compaction nothing = publisher.compact(empty.getPath(), 1);
    EXPECT_EQ(nothing.manifests + nothing.packs + nothing.bytes, 0U) << "A tree that has published nothing yet has nothing to remove.";

    // Files of the channels folder that are no channel pointers stay as they are.
    test::TestFiles::write(tree.getPath() / PublicationLayout::kChannelsFolder / "notes.txt", "notes");
    const tools::content::ChannelPublisher::Compaction compaction = publisher.compact(tree.getPath(), 1);
    EXPECT_EQ(compaction.manifests, 2U);
    EXPECT_EQ(compaction.packs, 1U) << "The pack of the second generation goes, while the first one still holds the large file of the last one.";
    EXPECT_TRUE(std::filesystem::exists(tree.getPath() / PublicationLayout::kChannelsFolder / "notes.txt"));

    // The current generation still verifies, and a new publish builds on it.
    std::set<std::string> left;
    for (const auto& [path, bytes] : test::ReleaseFiles::read(tree.getPath())) {
        left.insert(path);
    }

    EXPECT_TRUE(left.contains(PublicationLayout::getManifestPath(last.manifest)));
    EXPECT_EQ(publish("6").generation, 4U);
}

// An app that someone installed long ago still asks for the shards of its release, which no generation of the channel names.
TEST_F(ChannelPublisherTest, CompactsNoPackThatARecordedReleaseNames) {
    static_cast<void>(publish("3"));
    const std::vector<std::filesystem::path> first = ship("4", 7);
    const std::vector<std::filesystem::path> second = ship("5", 8);

    const tools::content::ChannelPublisher::Compaction compaction = publisher.compact(tree.getPath(), 1);
    EXPECT_EQ(compaction.manifests, 2U);
    EXPECT_EQ(compaction.packs, 1U) << "Only the pack of the second generation goes, which no release holds.";
    EXPECT_EQ(compaction.releases, 0U);
    EXPECT_EQ(compaction.keptReleases, 2U);
    EXPECT_TRUE(areThere(first));
    EXPECT_TRUE(areThere(second));
}

TEST_F(ChannelPublisherTest, CompactsTheReleasesBeforeTheOldestBuild) {
    static_cast<void>(publish("3"));
    const std::vector<std::filesystem::path> first = ship("4", 7);
    const std::vector<std::filesystem::path> second = ship("5", 8);
    static_cast<void>(publisher.compact(tree.getPath(), 1));

    const tools::content::ChannelPublisher::Compaction compaction = publisher.compact(tree.getPath(), 1, 8);
    EXPECT_EQ(compaction.manifests, 0U);
    EXPECT_EQ(compaction.packs, first.size());
    EXPECT_EQ(compaction.releases, 1U);
    EXPECT_EQ(compaction.keptReleases, 1U);
    EXPECT_FALSE(areThere(first));
    EXPECT_TRUE(areThere(second));
    EXPECT_EQ(publish("6").generation, 4U) << "The channel keeps every pack that its next generation builds on.";
}

TEST_F(ChannelPublisherTest, RefusesChannelNamesThatLeaveTheChannelsFolder) {
    // A damaged file next to the channels folder shows that a refused name reads nothing, and the tree stays as it was.
    std::filesystem::create_directories(tree.getPath() / PublicationLayout::kChannelsFolder);
    test::TestFiles::write(tree.getPath() / "x.hchannel", "not a channel");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(publisher.publish(io::MemoryPackage("source", makeFiles("3")), tree.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "../x"})); }), "A publication needs the name of a channel, with at most 64 lowercase letters, digits, dashes and dots, not \"../x\".");
    EXPECT_EQ(test::ReleaseFiles::read(tree.getPath()).size(), 1U);
}

TEST_F(ChannelPublisherTest, RefusesTheChannelOfAnotherApp) {
    static_cast<void>(publish("3"));
    Files other = makeFiles("3");
    other["haylen.json"] = test::TestFiles::bytes(R"({"name": "Other", "identifier": "com.haylen.app.other"})");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(publisher.publish(io::MemoryPackage("source", other), tree.getPath(), {.profile = "desktop", .appBuild = 7, .channel = "stable"})); }), "The channel \"stable\" of the tree belongs to another app.");
}

} // namespace haylen::content
