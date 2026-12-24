#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "content/BytecodeCompiler.hpp"
#include "content/ReleaseBuilder.hpp"
#include "content/ReleaseInspector.hpp"
#include "content/ReleasePackage.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/lua/Application.hpp"
#include "support/ReleaseFiles.hpp"
#include "support/ReleaseFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::content {

// The release scenarios that a shipped app goes through: a small offline game and a game of many shards that changes one file.
class ReleaseAcceptanceTest : public ::testing::Test {
  protected:
    using Files = std::map<std::string, std::vector<std::uint8_t>>;

    static constexpr std::size_t kMegabyte = 1024 * 1024;
    static constexpr std::string_view kMenuSource = "local menu = {title = 'The menu of the release test'}\nreturn menu";

    [[nodiscard]] static Files makeGame() {
        Files files;
        const auto text = [&files](const std::string& path, std::string_view content) { files.emplace(path, test::TestFiles::bytes(std::string(content))); };
        text("haylen.json", R"({"name": "Acceptance", "identifier": "com.haylen.app.tests", "lua": {"autoloads": ["state.player"]}})");
        text("source/main.lua", "local menu = require('scenes.menu')\nloaded = menu.title");
        text("source/scenes/menu.lua", kMenuSource);
        text("source/scenes/island.lua", "return {title = 'The island of the release test'}");
        text("source/state/player.lua", "return {name = 'The player of the release test'}");
        text("content/data/enemies.json", R"({"enemies": ["the slime of the release test", "the bat of the release test"]})");
        files.emplace("content/images/hero.png", test::TestFiles::pngImage(64, 64, 0x3366CCFF));
        files.emplace("content/music/theme.ogg", test::TestFiles::randomBytes(kMegabyte, 99));
        return files;
    }

    [[nodiscard]] static bool holds(const std::vector<std::uint8_t>& file, std::span<const std::uint8_t> part) {
        return std::search(file.begin(), file.end(), part.begin(), part.end()) != file.end();
    }

    [[nodiscard]] tools::content::ReleaseInspector makeInspector() const {
        return {release.getKeys(), {release.getSigningKey().getVerifyingKey()}};
    }

    test::ReleaseFixture release{std::make_shared<lua::content::BytecodeCompiler>()};
};

TEST_F(ReleaseAcceptanceTest, ShipsASmallGameWithoutAnyReadableFile) {
    const Files game = makeGame();
    release.build(haylen::io::MemoryPackage("source", game));

    // The release is the two manifests and one shard of each domain, and no file of it holds a path, a line of code or a byte of an asset.
    const auto shipped = test::ReleaseFiles::read(release.getFolder());
    ASSERT_EQ(shipped.size(), 4U);
    EXPECT_TRUE(shipped.contains(std::string(haylen::content::ReleasePackage::kAppManifestFile)));
    EXPECT_TRUE(shipped.contains(std::string(haylen::content::ReleasePackage::kContentManifestFile)));

    for (const auto& [name, bytes] : shipped) {
        for (const auto& [path, content] : game) {
            EXPECT_FALSE(holds(bytes, test::TestFiles::bytes(path))) << name << " names " << path;
            EXPECT_FALSE(holds(bytes, std::span(content).first(std::min<std::size_t>(content.size(), 24)))) << name << " holds the start of " << path;
        }

        EXPECT_FALSE(holds(bytes, test::TestFiles::bytes("release test"))) << name;
    }

    EXPECT_EQ(makeInspector().verify(release.getFolder()).files, game.size());
    EXPECT_EQ(release.open()->readAsset("images/hero.png"), game.at("content/images/hero.png"));
}

TEST_F(ReleaseAcceptanceTest, SplitsALargeGameIntoShardsAndPatchesOnlyWhatChanged) {
    // A small shard target stands for the target of a game of many gigabytes, so the content spans many shards.
    Files game = makeGame();
    for (int index = 0; index < 18; ++index) {
        game.emplace("content/world/region" + std::to_string(index) + ".bin", test::TestFiles::randomBytes(kMegabyte / 4, static_cast<std::uint64_t>(index + 1)));
    }

    const std::uint64_t target = kMegabyte;
    release.build(haylen::io::MemoryPackage("source", game), target);
    const tools::content::ReleaseInspector::Report base = makeInspector().inspect(release.getFolder());
    ASSERT_GE(base.content.envelope.shards.size(), 6U);

    game["content/world/region5.bin"][kMegabyte / 8] ^= 1;
    release.build(haylen::io::MemoryPackage("source", game), target);
    const tools::content::ReleaseInspector::Report update = makeInspector().inspect(release.getFolder());
    const tools::content::ReleaseInspector::Difference difference = tools::content::ReleaseInspector::compare(base.content, update.content);
    ASSERT_EQ(difference.newShards.size(), 1U);
    EXPECT_LT(difference.newShards.front().fileSize, kMegabyte / 2) << "The new shard holds the changed region alone, and the earlier shards stay.";
    EXPECT_LT(difference.downloadBytes, kMegabyte / 2) << "An update downloads the chunks around the change, never the game.";
    EXPECT_EQ(difference.changedFiles, std::vector<std::string>{"content/world/region5.bin"});
    EXPECT_EQ(release.open()->readAsset("world/region5.bin"), game.at("content/world/region5.bin"));
}

} // namespace haylen::lua::content
