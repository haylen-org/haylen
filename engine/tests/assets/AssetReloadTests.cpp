#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/graphics/Texture.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::assets {

TEST(AssetReloadTest, UpdatesTexturesInPlaceAndDropsOtherAssets) {
    test::EngineFixture fixture({{"content/hero.png", test::TestFiles::toText(test::TestFiles::pngImage(4, 4, 0xFF0000FFU))}, {"content/data.json", R"({"level": 1})"}});
    Manager& assets = fixture.engine().getAssets();
    const graphics::Texture hero = assets.load<graphics::Texture>("texture", "hero.png");
    EXPECT_EQ(assets.load<std::shared_ptr<const core::Json>>("json", "data.json")->at("level"), 1);
    EXPECT_EQ(hero.getWidth(), 4);

    fixture.package().setFile("content/hero.png", test::TestFiles::pngImage(8, 2, 0x00FF00FFU));
    fixture.package().setFile("content/data.json", test::TestFiles::bytes(R"({"level": 2})"));
    EXPECT_EQ(assets.reload("hero.png"), (Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(hero.getWidth(), 8);
    EXPECT_EQ(hero.getHeight(), 2);
    EXPECT_EQ(assets.reload("data.json"), Manager::Reload{});
    EXPECT_EQ(assets.load<std::shared_ptr<const core::Json>>("json", "data.json")->at("level"), 2);
    EXPECT_EQ(assets.reload("missing.png"), Manager::Reload{});

    fixture.package().setFile("content/hero.png", test::TestFiles::bytes("broken"));
    EXPECT_THROW(static_cast<void>(assets.reload("hero.png")), std::runtime_error);
}

} // namespace haylen::assets
