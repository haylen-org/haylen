#include <gtest/gtest.h>

#include <cstddef>
#include <map>
#include <memory>
#include <string>

#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tiled {

class MapAssetTest : public testing::Test {
  protected:
    using Map = std::shared_ptr<Map2D>;

    // A map of 2 tiles of 16 pixels in one image, which stand the pixels of the spacing apart.
    [[nodiscard]] static std::string map(const std::string& image, int spacing) {
        const core::Json tileset{{"firstgid", 1}, {"name", "tiles"}, {"tilewidth", 16}, {"tileheight", 16}, {"tilecount", 2}, {"columns", 2}, {"spacing", spacing}, {"image", image}, {"imagewidth", 32 + spacing}, {"imageheight", 16}};
        const core::Json ground{{"id", 1}, {"name", "ground"}, {"type", "tilelayer"}, {"width", 2}, {"height", 1}, {"data", {1, 2}}};
        const core::Json document{{"type", "map"}, {"orientation", "orthogonal"}, {"renderorder", "right-down"}, {"width", 2}, {"height", 1}, {"tilewidth", 16}, {"tileheight", 16}, {"infinite", false}, {"tilesets", core::Json::array({tileset})}, {"layers", core::Json::array({ground})}};
        return document.dump();
    }

    [[nodiscard]] static std::map<std::string, std::string> files() {
        return {
            {"content/maps/touching.tmj", map("touching.png", 0)},
            {"content/maps/spaced.tmj", map("spaced.png", 2)},
            {"content/maps/touching.png", test::TestFiles::toText(test::TestFiles::pngImage(32, 16, 0xFFFFFFFFU))},
            {"content/maps/spaced.png", test::TestFiles::toText(test::TestFiles::pngImage(34, 16, 0xFFFFFFFFU))},
        };
    }

    [[nodiscard]] Map load(const std::string& path, const core::Json& options = core::Json::object()) {
        return fixture.engine().getAssets().load<Map>("tiled", path, options);
    }

    [[nodiscard]] static int getMipLevels(const Map& map) {
        return map->tilesets.front().tileset->getTexture(0).getMipLevels();
    }

    test::EngineFixture fixture{files()};
};

TEST_F(MapAssetTest, OptionsThatMeanTheSameLoadAMapOnce) {
    const Map preloaded = load("maps/spaced.tmj");
    const std::size_t cached = fixture.engine().getAssets().getCachedCount();
    EXPECT_EQ(load("maps/spaced.tmj", {{"filter", "linear"}}), preloaded);
    EXPECT_EQ(load("./maps/spaced.tmj", {{"wrap", "clamp"}}), preloaded);
    EXPECT_EQ(fixture.engine().getAssets().getCachedCount(), cached);

    EXPECT_NE(load("maps/spaced.tmj", {{"filter", "nearest"}}), preloaded);
}

// A mipmap of tiles that touch mixes neighbors, which draws the grid of a map seen from far away.
TEST_F(MapAssetTest, TilesThatTouchKeepNoMipmapsUnlessTheMapAsksForThem) {
    EXPECT_EQ(getMipLevels(load("maps/touching.tmj")), 1);
    EXPECT_GT(getMipLevels(load("maps/touching.tmj", {{"mipmaps", true}})), 1);
    EXPECT_GT(getMipLevels(load("maps/spaced.tmj")), 1);
}

} // namespace haylen::tiled
