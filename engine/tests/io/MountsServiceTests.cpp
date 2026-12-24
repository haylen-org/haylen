#include <gtest/gtest.h>

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <system_error>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/io/Package.hpp"
#include "support/ContractFailure.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/PluginPackage.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/ZipArchives.hpp"

namespace haylen::io {

// Plugins of every language mount packages over the package of the app through `haylen.io.Mounts`, such as a mod whose files cover the files of the app.
class MountsServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::uint8_t> bytes(const std::string& text) {
        return {text.begin(), text.end()};
    }

    [[nodiscard]] static std::string text(const std::filesystem::path& path) {
        const std::u8string written = path.u8string();
        return {written.begin(), written.end()};
    }

    // The package of the plugin outlives the engine, as a plugin keeps its package until the engine releases it.
    MemoryPackage modFiles{"castle-mod", {{"content/levels/one.json", bytes(R"({"name": "mod"})")}, {"content/levels/three.json", bytes(R"({"name": "three"})")}}};
    test::PluginPackage mod{modFiles};
    test::EngineFixture fixture{{{"content/levels/one.json", R"({"name": "app"})"}, {"content/levels/two.json", R"({"name": "two"})"}}};
};

TEST_F(MountsServiceTest, AMountedPackageCoversTheAssetsOfTheApp) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto mounts = engine.getClient<MountsClient>();
    const HaylenHandle mount = mounts.add("castle-mod", mod.getClient(), test::Owners::make(engine));

    // The asset of the mod covers the asset of the app, the other assets of the app stay, and listings merge both packages.
    const auto level = engine.getAssets().load<std::shared_ptr<const core::Json>>("json", "levels/one.json");
    EXPECT_EQ(level->at("name").get<std::string>(), "mod");
    EXPECT_EQ(engine.getPackage().readAssetText("levels/two.json"), R"({"name": "two"})");
    EXPECT_EQ(engine.getPackage().listAssets("levels"), (std::vector<std::string>{"levels/one.json", "levels/three.json", "levels/two.json"}));

    // Once the mount ends, the app reads its own files again, and the engine lets the package of the plugin go.
    mounts.remove(mount);
    EXPECT_EQ(engine.getPackage().readAssetText("levels/one.json"), R"({"name": "app"})");
    EXPECT_FALSE(engine.getPackage().assetExists("levels/three.json"));
    EXPECT_EQ(mod.getReleases(), 1);
    EXPECT_THROW(mounts.remove(mount), core::ContractError);
}

TEST_F(MountsServiceTest, AMountEndsWithItsOwner) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const auto lifetimes = engine.getClient<core::LifetimesClient>();
    const auto mounts = engine.getClient<MountsClient>();
    const HaylenOwner owner = lifetimes.create({});
    mounts.add("castle-mod", mod.getClient(), owner);
    EXPECT_TRUE(engine.getPackage().assetExists("levels/three.json"));

    lifetimes.end(owner);
    EXPECT_FALSE(engine.getPackage().assetExists("levels/three.json"));
    EXPECT_EQ(mod.getReleases(), 1);
}

TEST_F(MountsServiceTest, RefusesAMountWithoutANameOrAPackage) {
    fixture.frames(1);
    const auto mounts = fixture.engine().getClient<MountsClient>();
    EXPECT_THROW(mounts.add("", mod.getClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_THROW(mounts.add("castle-mod", PackageClient(), test::Owners::make(fixture.engine())), core::ContractError);
    EXPECT_EQ(mod.getReleases(), 0);
}

TEST_F(MountsServiceTest, AFolderAndAZipFileOfTheDiskCoverTheAssetsOfTheApp) {
    fixture.frames(1);
    const Package& package = fixture.engine().getPackage();
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const auto mounts = fixture.engine().getClient<MountsClient>();
    const test::TemporaryDirectory disk;
    disk.write("castle/content/levels/one.json", "folder");
    disk.write("castle/content/levels/four.json", "four");
    test::ZipArchives::write(disk.getPath() / "island.zip", {{.name = "content/levels/one.json", .bytes = bytes("zip")}});

    // The package mounted last covers the ones before it, and each one ends with its owner or its handle.
    const HaylenOwner owner = lifetimes.create({});
    mounts.addPath(text(disk.getPath() / "castle"), owner);
    const HaylenHandle archive = mounts.addPath(text(disk.getPath() / "island.zip"), test::Owners::make(fixture.engine()));
    EXPECT_EQ(package.readAssetText("levels/one.json"), "zip");
    EXPECT_EQ(package.listAssets("levels"), (std::vector<std::string>{"levels/four.json", "levels/one.json", "levels/two.json"}));
    mounts.remove(archive);
    EXPECT_EQ(package.readAssetText("levels/one.json"), "folder");
    lifetimes.end(owner);
    EXPECT_EQ(package.readAssetText("levels/one.json"), R"({"name": "app"})");

    disk.write("notes.txt", "no package");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { mounts.addPath("mods/castle", test::Owners::make(fixture.engine())); }), "invalid");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { mounts.addPath(text(disk.getPath() / "missing"), test::Owners::make(fixture.engine())); }), "notFound");
    EXPECT_EQ(test::ContractFailure::codeOf([&] { mounts.addPath(text(disk.getPath() / "notes.txt"), test::Owners::make(fixture.engine())); }), "failed");
}

// A mod comes from someone else, so a link in its folder never hands the app a file of the machine.
TEST_F(MountsServiceTest, AFolderOfTheDiskFollowsNoLinkOutOfIt) {
    fixture.frames(1);
    const Package& package = fixture.engine().getPackage();
    const test::TemporaryDirectory disk;
    disk.write("private/diary.txt", "private");
    disk.write("castle/content/real/map.txt", "map");
    std::error_code error;
    std::filesystem::create_directory_symlink(disk.getPath() / "private", disk.getPath() / "castle/content/leak", error);
    if (error) {
        GTEST_SKIP() << "The system lets this account make no symbolic link.";
    }

    std::filesystem::create_symlink(disk.getPath() / "private/diary.txt", disk.getPath() / "castle/content/diary.txt");
    std::filesystem::create_symlink(disk.getPath() / "castle/content/real/map.txt", disk.getPath() / "castle/content/map.txt");
    fixture.engine().getClient<MountsClient>().addPath(text(disk.getPath() / "castle"), test::Owners::make(fixture.engine()));

    EXPECT_EQ(package.readAssetText("map.txt"), "map");
    for (const std::string leak : {"diary.txt", "leak/diary.txt"}) {
        EXPECT_FALSE(package.assetExists(leak)) << leak;
        EXPECT_THROW(static_cast<void>(package.readAssetText(leak)), std::runtime_error) << leak;
    }

    EXPECT_EQ(package.listAssets(""), (std::vector<std::string>{"levels/one.json", "levels/two.json", "map.txt", "real/map.txt"}));
}

} // namespace haylen::io
