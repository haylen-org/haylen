#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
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
#include "support/EngineFixture.hpp"
#include "support/PluginPackage.hpp"

namespace haylen::io {

// Plugins of every language mount packages over the package of the app through `haylen.io.Mounts`, such as a mod whose files cover the files of the app.
class MountsServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] static std::vector<std::uint8_t> bytes(const std::string& text) {
        return {text.begin(), text.end()};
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
    const HaylenHandle mount = mounts.add("castle-mod", mod.getClient(), 0);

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
    static_cast<void>(mounts.add("castle-mod", mod.getClient(), owner));
    EXPECT_TRUE(engine.getPackage().assetExists("levels/three.json"));

    lifetimes.end(owner);
    EXPECT_FALSE(engine.getPackage().assetExists("levels/three.json"));
    EXPECT_EQ(mod.getReleases(), 1);
}

TEST_F(MountsServiceTest, RefusesAMountWithoutANameOrAPackage) {
    fixture.frames(1);
    const auto mounts = fixture.engine().getClient<MountsClient>();
    EXPECT_THROW(static_cast<void>(mounts.add("", mod.getClient(), 0)), core::ContractError);
    EXPECT_THROW(static_cast<void>(mounts.add("castle-mod", PackageClient(), 0)), core::ContractError);
    EXPECT_EQ(mod.getReleases(), 0);
}

} // namespace haylen::io
