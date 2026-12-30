#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "content/RecordCache.hpp"
#include "content/ReleaseBuilder.hpp"
#include "content/ReleasePackage.hpp"
#include "content/format/Catalog.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/content/ModuleCompiler.hpp"
#include "haylen/gpu/Language.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "support/Failure.hpp"
#include "support/MarkingModuleCompiler.hpp"
#include "support/ReleaseFiles.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/ShaderPackages.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::content {

class ReleaseBuilderTest : public ::testing::Test {
  protected:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    static constexpr std::size_t kMegabyte = 1024 * 1024;
    // Where a manifest holds the version of its format, after the eight bytes that name its kind.
    static constexpr std::uintmax_t kVersionOffset = 8;
    static constexpr std::string_view kManifest = R"({"name": "Release Test", "identifier": "com.haylen.app.tests", "version": "1.0.0", "plugins": {"ads": {}}})";

    // A package whose files read as other bytes the second time they open, like files that change while a release builds.
    class ChangingPackage final : public io::Package {
      public:
        explicit ChangingPackage(Files contents) : files(std::move(contents)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "changing";
        }
        [[nodiscard]] bool exists(std::string_view path) const override {
            return files.contains(std::string(path));
        }
        [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const override {
            return files.at(std::string(path)).size();
        }
        [[nodiscard]] std::unique_ptr<io::PackageReader> openReader(std::string_view path) const override {
            std::vector<std::uint8_t> bytes = files.at(std::string(path));
            if (++opened[std::string(path)] > 1 && !bytes.empty()) {
                bytes.back() ^= 1;
            }

            return std::make_unique<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes)));
        }
        [[nodiscard]] std::vector<std::string> list(std::string_view folder) const override {
            std::vector<std::string> paths;
            for (const auto& [path, bytes] : files) {
                if (path.starts_with(std::string(folder) + "/")) {
                    paths.push_back(path);
                }
            }

            return paths;
        }

      private:
        Files files;
        mutable std::map<std::string, int> opened;
    };

    [[nodiscard]] static Files makeFiles() {
        Files files;
        const auto text = [&files](const std::string& path, const std::string& content) { files.emplace(path, test::TestFiles::bytes(content)); };
        text("haylen.json", std::string(kManifest));
        text("source/main.lua", "loaded = true");
        text("plugins/ads/plugin.json", R"({"contract": 1, "id": "ads", "version": "1.0.0", "platforms": ["ios"]})");
        text("plugins/ads/source/init.lua", "return {}");
        text("content/data/config.json", R"({"level": 3})");
        files.emplace("content/world/terrain.bin", test::TestFiles::randomBytes(3 * kMegabyte, 1));
        return files;
    }

    ReleaseBuilder::Result build(const io::Package& source, const std::string& name, const std::string& earlier = "", std::shared_ptr<const RecordCache> cache = nullptr, std::uint64_t shardTarget = ContentBuilder::kDefaultShardTarget) const {
        const ReleaseBuilder builder(fixture.getKeys(), fixture.getContentKey()->getId(), std::make_shared<const SigningKey>(test::ReleaseFixture::makeKey(101)), std::move(cache));
        const std::optional<std::filesystem::path> previous = earlier.empty() ? std::nullopt : std::optional(directory.getPath() / earlier);
        return builder.build(source, fixture.getCompiler(), directory.getPath() / name, previous, {.profile = std::string(test::ReleaseFixture::kProfile), .appBuild = test::ReleaseFixture::kAppBuild, .shardTarget = shardTarget});
    }

    [[nodiscard]] std::unique_ptr<io::Package> open(const std::string& name) const {
        return fixture.open(io::Package::openFolder(directory.getPath() / name));
    }

    test::ReleaseFixture fixture{std::make_shared<test::MarkingModuleCompiler>()};
    test::TemporaryDirectory directory;
};

TEST_F(ReleaseBuilderTest, ReleasesOnlyThePackageOfTheApp) {
    // The folder of an app also holds its native code, its signing keys, notes, plugins it does not list and files of file managers, none of which ship, while the content of a listed plugin ships next to the content of the app.
    const test::TemporaryDirectory app;
    for (const auto& [path, bytes] : makeFiles()) {
        app.write(path, std::string(bytes.begin(), bytes.end()));
    }

    const std::vector<std::uint8_t> shader = test::ShaderPackages::write(test::ShaderPackages::small());
    app.write("haylen-shaders/mesh3d.shader", std::string(shader.begin(), shader.end()));
    app.write("haylen-asset-ids.json", R"({"ids": {"config": "data/config.json"}})");
    app.write("plugins/unused/plugin.json", R"({"contract": 1, "id": "unused", "version": "1.0.0", "platforms": ["ios"]})");
    app.write("plugins/unused/source/init.lua", "return {}");
    app.write("plugins/unused/content/banner.png", "unused");
    app.write("plugins/ads/content/banner.png", "banner");
    app.write("plugins/ads/android/build.gradle.kts", "plugins {}");
    app.write("native/apple/AppBridge.swift", "import Foundation");
    app.write("platform/android/keystore/release.properties", "alias=upload");
    app.write("content/.DS_Store", "finder");
    app.write("notes.txt", "notes");
    static_cast<void>(build(*io::Package::openFolder(app.getPath()), "release"));

    const std::unique_ptr<io::Package> release = open("release");
    EXPECT_EQ(release->list(""), (std::vector<std::string>{"content/data/config.json", "content/world/terrain.bin", "haylen-asset-ids.json", "haylen-shaders/mesh3d.shader", "haylen.json", "plugins/ads/content/banner.png", "plugins/ads/plugin.json", "plugins/ads/source/init.lua", "source/main.lua"}));
    EXPECT_EQ(release->readAssetText("@ads/banner.png"), "banner") << "The content of a plugin ships in the content domain of the release, which its prefix reaches.";
    EXPECT_EQ(release->readText("haylen-asset-ids.json"), R"({"ids": {"config": "data/config.json"}})") << "The index of the ids of the assets ships in the app domain.";
    for (const auto& [name, bytes] : test::ReleaseFiles::read(directory.getPath() / "release")) {
        EXPECT_TRUE(name.ends_with(".hpak") || name.ends_with(".hmanifest")) << name;
    }
}

// The modules of the app and of its plugins reach the release as the compiler wrote them, and the manifest of the app domain names its format, which a build that loads them must name too.
TEST_F(ReleaseBuilderTest, CompilesTheModulesWithItsCompiler) {
    build(io::MemoryPackage("source", makeFiles()), "compiled");
    const std::unique_ptr<io::Package> release = open("compiled");
    EXPECT_EQ(release->readText("source/main.lua"), "compiled source/main.lua: loaded = true");
    EXPECT_EQ(release->readText("plugins/ads/source/init.lua"), "compiled plugins/ads/source/init.lua: return {}");
    EXPECT_TRUE(release->isModuleBytecode("source/main.lua"));
    EXPECT_EQ(release->readText("content/data/config.json"), R"({"level": 3})");

    const VerifyingKey trusted = fixture.getSigningKey().getVerifyingKey();
    Compatibility compatibility = fixture.getCompatibility();
    compatibility.moduleAbi = "marked-2";
    EXPECT_THROW(static_cast<void>(ReleasePackage::open(io::Package::openFolder(directory.getPath() / "compiled"), fixture.getKeys(), std::span(&trusted, 1), compatibility)), Error);
}

// The code of each shader language lies in shards of its own, so a page downloads its language alone, while the package reads back as it was.
TEST_F(ReleaseBuilderTest, KeepsTheCodeOfEachShaderLanguageInShardsOfItsOwn) {
    Files files = makeFiles();
    const std::vector<std::uint8_t> shader = test::ShaderPackages::write(test::ShaderPackages::withStages(16));
    files["content/shaders/sea.shader"] = shader;
    static_cast<void>(build(io::MemoryPackage("source", files), "release"));
    EXPECT_EQ(open("release")->read("content/shaders/sea.shader"), shader);

    const ReleaseBuilder builder(fixture.getKeys(), fixture.getContentKey()->getId(), std::make_shared<const SigningKey>(test::ReleaseFixture::makeKey(101)));
    const Catalog catalog = builder.readManifest(directory.getPath() / "release" / ReleasePackage::kContentManifestFile).decryptCatalog(*fixture.getKeys());
    std::map<std::uint32_t, std::set<gpu::Language>> languages;
    for (std::uint64_t index = 0; index < catalog.getChunkCount(); ++index) {
        const Catalog::Chunk chunk = catalog.getChunk(index);
        languages[chunk.shard].insert(chunk.language);
    }

    std::set<gpu::Language> found;
    for (const auto& [shard, held] : languages) {
        EXPECT_EQ(held.size(), 1U) << "The shard " << shard << " holds the code of several languages.";
        found.insert(held.begin(), held.end());
    }

    EXPECT_EQ(found, (std::set{gpu::Language::None, gpu::Language::MetalMacos, gpu::Language::Glsl430}));
}

// The code that the compiler of a language runtime wrote under the source folder of the app reaches the release encrypted as it is, marked as compiled code, while the same suffix elsewhere stays data.
TEST_F(ReleaseBuilderTest, MarksTheCodeOfTheCompilersOfLanguageRuntimes) {
    Files files = makeFiles();
    files.emplace("source/tiny/main.tinyc", test::TestFiles::bytes("tinyc 1\nlog Hello\n"));
    files.emplace("source/tiny/notes.txt", test::TestFiles::bytes("notes"));
    files.emplace("plugins/ads/source/banner.tinyc", test::TestFiles::bytes("tinyc 1\n"));
    const std::shared_ptr<const SigningKey> signing = std::make_shared<const SigningKey>(test::ReleaseFixture::makeKey(101));
    const ReleaseBuilder builder(fixture.getKeys(), fixture.getContentKey()->getId(), signing);
    static_cast<void>(builder.build(io::MemoryPackage("source", files), fixture.getCompiler(), directory.getPath() / "compiled", std::nullopt, {.profile = std::string(test::ReleaseFixture::kProfile), .appBuild = test::ReleaseFixture::kAppBuild, .compiledCode = {".tinyc"}}));

    const Catalog catalog = builder.readManifest(directory.getPath() / "compiled" / ReleasePackage::kAppManifestFile).decryptCatalog(*fixture.getKeys());
    // clang-format off
    const auto kindOf = [&catalog](std::string_view path) {
        const std::optional<std::uint64_t> index = catalog.findFile(path);
        EXPECT_TRUE(index.has_value()) << path;
        return index ? catalog.getFile(*index).kind : Catalog::Kind::File;
    };
    // clang-format on
    EXPECT_EQ(kindOf("source/tiny/main.tinyc"), Catalog::Kind::CompiledCode);
    EXPECT_EQ(kindOf("source/tiny/notes.txt"), Catalog::Kind::File);
    EXPECT_EQ(kindOf("plugins/ads/source/banner.tinyc"), Catalog::Kind::File);
    EXPECT_EQ(kindOf("source/main.lua"), Catalog::Kind::ModuleBytecode);
    EXPECT_EQ(open("compiled")->readText("source/tiny/main.tinyc"), "tinyc 1\nlog Hello\n");
}

// A clean build machine follows the release that shipped, such as the files of the depots of a store, where packs keep their shards in folders of their own, and builds again only the content whose shards the folder lacks.
TEST_F(ReleaseBuilderTest, FollowsAReleaseThatAStoreLaidOutInFoldersOfItsOwn) {
    const io::MemoryPackage source("source", makeFiles());
    const ReleaseBuilder::Result first = build(source, "first", "", nullptr, 3 * kMegabyte / 2);
    ASSERT_GE(first.content.shards.size(), 3U);
    const std::filesystem::path depot = directory.getPath() / "depot";
    std::filesystem::create_directories(depot / "app");
    std::filesystem::create_directories(depot / "packs" / "expansion");

    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(directory.getPath() / "first")) {
        std::filesystem::copy_file(entry.path(), depot / "app" / entry.path().filename());
    }

    const ShardReference& packed = first.content.shards.front();
    const ShardReference& lost = first.content.shards.back();
    std::filesystem::rename(depot / "app" / packed.getFileName(), depot / "packs" / "expansion" / packed.getFileName());
    ASSERT_TRUE(std::filesystem::remove(depot / "app" / lost.getFileName()));

    const ReleaseBuilder::Result second = build(source, "second", "depot", nullptr, 3 * kMegabyte / 2);
    EXPECT_EQ(second.content.statistics.missingShards, 1U);
    EXPECT_EQ(second.content.keptShards, first.content.shards.size() - 1);
    EXPECT_NE(std::ranges::find(second.content.shards, packed), second.content.shards.end()) << "The shard in the folder of its pack stays as it was.";
    EXPECT_GT(second.content.statistics.newChunks, 0U) << "The content of the lost shard is built again.";
    EXPECT_EQ(open("second")->read("content/world/terrain.bin"), makeFiles().at("content/world/terrain.bin"));

    // A folder that holds two releases, or none, names no release to follow.
    std::filesystem::copy_file(depot / "app" / ReleasePackage::kAppManifestFile, depot / "packs" / ReleasePackage::kAppManifestFile);
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(build(source, "third", "depot")); }), "The folder \"" + depot.generic_string() + "\" holds \"" + std::string(ReleasePackage::kAppManifestFile) + "\" more than once, so it holds more than one release. Name the folder of one release.");
    std::filesystem::create_directories(directory.getPath() / "empty");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(build(source, "fourth", "empty")); }), "The folder \"" + (directory.getPath() / "empty").generic_string() + "\" holds no \"" + std::string(ReleasePackage::kAppManifestFile) + "\", so it holds no release to follow.");
}

TEST_F(ReleaseBuilderTest, BuildsTheSameBytesWithAndWithoutItsCache) {
    const io::MemoryPackage source("source", makeFiles());
    const auto cache = std::make_shared<const RecordCache>(directory.getPath() / "cache");
    static_cast<void>(build(source, "plain"));
    const ReleaseBuilder::Result cold = build(source, "cold", "", cache);
    const ReleaseBuilder::Result warm = build(source, "warm", "", cache);

    EXPECT_EQ(cold.content.statistics.cachedChunks, 0U);
    EXPECT_EQ(warm.content.statistics.cachedChunks, warm.content.statistics.newChunks) << "A warm cache seals no chunk again.";
    EXPECT_EQ(warm.app.statistics.cachedChunks, warm.app.statistics.newChunks);
    EXPECT_EQ(test::ReleaseFiles::read(directory.getPath() / "cold"), test::ReleaseFiles::read(directory.getPath() / "plain"));
    EXPECT_EQ(test::ReleaseFiles::read(directory.getPath() / "warm"), test::ReleaseFiles::read(directory.getPath() / "plain"));
}

TEST_F(ReleaseBuilderTest, KeepsUnchangedShardsByteForByte) {
    Files files = makeFiles();
    const ReleaseBuilder::Result base = build(io::MemoryPackage("source", files), "base");
    const auto before = test::ReleaseFiles::read(directory.getPath() / "base");

    files["content/data/config.json"] = test::TestFiles::bytes(R"({"level": 4})");
    const ReleaseBuilder::Result update = build(io::MemoryPackage("source", files), "update", "base");
    const auto after = test::ReleaseFiles::read(directory.getPath() / "update");

    EXPECT_EQ(update.app.statistics.newChunks, 0U);
    EXPECT_EQ(update.content.statistics.newChunks, 1U);
    EXPECT_EQ(after.at(std::string(ReleasePackage::kAppManifestFile)), before.at(std::string(ReleasePackage::kAppManifestFile))) << "An unchanged domain signs the same manifest.";

    for (const ShardReference& shard : base.content.shards) {
        EXPECT_EQ(after.at(shard.getFileName()), before.at(shard.getFileName())) << "Unrelated shards stay byte for byte.";
    }

    ASSERT_EQ(update.content.shards.size(), base.content.shards.size() + 1);
    EXPECT_EQ(update.content.keptShards, base.content.shards.size());
    EXPECT_LT(update.content.shards.back().fileSize, 4096U) << "The new shard holds only the changed chunk.";
    EXPECT_EQ(after.size(), before.size() + 1);
    EXPECT_EQ(open("update")->readAssetText("data/config.json"), R"({"level": 4})");

    // A changed module of Lua adds a shard with its bytecode to the domain of the app and leaves the content as it is.
    files = makeFiles();
    files["source/main.lua"] = test::TestFiles::bytes("loaded = 'again'");
    const ReleaseBuilder::Result code = build(io::MemoryPackage("source", files), "code", "base");
    const auto changed = test::ReleaseFiles::read(directory.getPath() / "code");
    EXPECT_EQ(code.app.statistics.newChunks, 1U);
    EXPECT_EQ(code.content.statistics.newChunks, 0U);
    ASSERT_EQ(code.app.shards.size(), base.app.shards.size() + 1);
    for (const ShardReference& shard : base.app.shards) {
        EXPECT_EQ(changed.at(shard.getFileName()), before.at(shard.getFileName())) << "Unrelated shards stay byte for byte.";
    }

    EXPECT_TRUE(open("code")->isModuleBytecode("source/main.lua"));
}

TEST_F(ReleaseBuilderTest, RepacksShardsThatLostMostOfTheirBytes) {
    Files files = makeFiles();
    files.emplace("content/world/rivers.bin", test::TestFiles::randomBytes(3 * kMegabyte, 2));
    const ReleaseBuilder::Result base = build(io::MemoryPackage("source", files), "base");
    ASSERT_EQ(base.content.shards.size(), 1U);

    // Dropping one of the two large files leaves less than half of the shard in use, so its live chunks move into a new shard.
    files.erase("content/world/rivers.bin");
    const ReleaseBuilder::Result update = build(io::MemoryPackage("source", files), "update", "base");
    EXPECT_EQ(update.content.statistics.droppedShards, 1U);
    EXPECT_EQ(update.content.keptShards, 0U);
    ASSERT_EQ(update.content.shards.size(), 1U);
    EXPECT_LT(update.content.shards.front().fileSize, base.content.shards.front().fileSize * 2 / 3);
    EXPECT_FALSE(std::filesystem::exists(directory.getPath() / "update" / base.content.shards.front().getFileName()));
    EXPECT_EQ(open("update")->readAsset("world/terrain.bin"), files.at("content/world/terrain.bin"));
}

TEST_F(ReleaseBuilderTest, RefusesFoldersAndAppsItCannotBuild) {
    const io::MemoryPackage source("source", makeFiles());
    static_cast<void>(build(source, "release"));
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(build(source, "release")); }), "The release folder \"" + (directory.getPath() / "release").generic_string() + "\" exists already. Build into a new folder.");

    Files broken = makeFiles();
    broken["haylen.json"] = test::TestFiles::bytes(R"({"name": "Release Test", "identifier": "com.haylen.app.tests", "build": "one"})");
    EXPECT_EQ(test::Failure::describe([&] { static_cast<void>(build(io::MemoryPackage("source", broken), "broken")); }), R"(The key "build" of "haylen.json" needs a whole number from 1 to 2100000000 that grows with every upload of the app, not "one".)");
}

TEST_F(ReleaseBuilderTest, StopsOnADamagedEarlierRelease) {
    const io::MemoryPackage source("source", makeFiles());
    const ReleaseBuilder::Result base = build(source, "base");
    ASSERT_FALSE(base.content.shards.empty());
    test::TestFiles::damage(directory.getPath() / "base" / base.content.shards.front().getFileName(), 1000);

    try {
        static_cast<void>(build(source, "update", "base"));
        FAIL() << "A damaged earlier shard must stop the build.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("damaged shard"), std::string::npos) << error.what();
    }
}

// The build folder of an app keeps its last release while Haylen updates, so the first build after an update finds one of another format there.
TEST_F(ReleaseBuilderTest, StartsAnewAfterAReleaseOfAnotherVersion) {
    const io::MemoryPackage source("source", makeFiles());
    const ReleaseBuilder::Result base = build(source, "base");
    ASSERT_FALSE(base.startsAnew);
    test::TestFiles::damage(directory.getPath() / "base" / ReleasePackage::kContentManifestFile, kVersionOffset);

    const ReleaseBuilder::Result update = build(source, "update", "base");
    EXPECT_TRUE(update.startsAnew);
    EXPECT_EQ(update.app.keptShards, 0U);
    EXPECT_EQ(update.content.keptShards, 0U);
    EXPECT_EQ(open("update")->read("content/world/terrain.bin"), makeFiles().at("content/world/terrain.bin"));
}

TEST_F(ReleaseBuilderTest, RefusesEarlierReleasesItCannotReuse) {
    const Files small{{"haylen.json", test::TestFiles::bytes(R"({"name": "Release Test", "identifier": "com.haylen.app.tests"})")}, {"source/main.lua", test::TestFiles::bytes("loaded = true")}};
    try {
        static_cast<void>(build(io::MemoryPackage("source", small), "first", "missing"));
        FAIL() << "A previous release that does not exist must stop the build.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The folder \"" + (directory.getPath() / "missing").generic_string() + "\" of the previous release does not exist.");
    }

    // The release of another app shares no file with this one, even when the same keys sign both.
    Files other = small;
    other["haylen.json"] = test::TestFiles::bytes(R"({"name": "Other", "identifier": "com.haylen.app.other"})");
    const ReleaseBuilder::Result foreign = build(io::MemoryPackage("source", other), "other");
    try {
        static_cast<void>(build(io::MemoryPackage("source", small), "second", "other"));
        FAIL() << "The release of another app must stop the build.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The earlier manifest \"" + foreign.app.manifest.toHex() + "\" belongs to another app or domain, so the build cannot reuse it.");
    }
}

TEST_F(ReleaseBuilderTest, StopsWhenAFileChangesWhileItBuilds) {
    const ChangingPackage source(makeFiles());
    try {
        static_cast<void>(build(source, "release"));
        FAIL() << "A file that changes while the release builds must stop it.";
    } catch (const std::runtime_error& error) {
        EXPECT_NE(std::string(error.what()).find("changed while the release was built"), std::string::npos) << error.what();
    }
}

} // namespace haylen::content
