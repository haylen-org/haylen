#include <gtest/gtest.h>

#include <string>

#include "support/LuaFixture.hpp"
#include "support/TiledMaps.hpp"

namespace haylen::lua::graphics2d {

TEST(TileMapRenderer2DLuaTest, DrawsMapsAndFollowsTheirEdits) {
    test::LuaFixture fixture(test::TiledMaps::packageFiles());
    // clang-format off
    fixture.runLua(R"(
        tiled = require('haylen.tiled')
        graphics2d = require('haylen.graphics2d')
        map = tiled.newMap(require('haylen.assets').load('maps/island.tmj'))
        drawing = graphics2d.newTileMapRenderer(map)
        camera = graphics2d.newCamera()
        require('haylen.scene').push({render = function()
            graphics2d.beginWorld(camera)
            drawing:update(0.1)
            if whole then
                drawing:draw(camera, {layer = 1})
            end
            drawing:drawLayer('ground', camera, {layer = 2})
        end})
    )");
    const auto sprites = [&] {
        fixture.frames(1);
        EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        return fixture.lua("return graphics2d.stats().sprites");
    };
    // clang-format on

    // The ground holds eleven tiles, and an edit of the map reaches the next draw.
    EXPECT_EQ(sprites(), "11");
    fixture.runLua("map:setTile('ground', 1, 2, 5)");
    EXPECT_EQ(sprites(), "12");
    // The whole map draws the ground a second time with the two tiles of the decor, its tile objects and the copies of its sky.
    fixture.runLua("whole = true");
    EXPECT_GT(std::stoi(sprites()), 26);

    EXPECT_NE(fixture.lua("drawing:draw(camera, {layer = 1, z = 2})").find("Unknown option \"z\""), std::string::npos);
    EXPECT_NE(fixture.lua("drawing:drawLayer('missing', camera)").find("The map has no layer named \"missing\"."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newTileMapRenderer(require('haylen.assets').load('maps/island.tmj'))").find("haylen.Map2D expected, got haylen.MapAsset2D"), std::string::npos);
}

TEST(TileMapRenderer2DLuaTest, CullsWithTheActiveCanvasAndPlacesWorldMaps) {
    test::LuaFixture fixture(test::TiledMaps::packageFiles());
    // clang-format off
    fixture.runLua(R"(
        tiled = require('haylen.tiled')
        graphics = require('haylen.graphics')
        graphics2d = require('haylen.graphics2d')
        drawing = graphics2d.newTileMapRenderer(tiled.newMap(require('haylen.assets').load('maps/island.tmj')))
        camera = graphics2d.newCamera()
        target = graphics.newRenderTarget(64, 64)
        require('haylen.scene').push({render = function()
            if canvas == 'target' then
                graphics2d.beginTarget(target, camera)
            else
                graphics2d.beginWorld(camera)
            end
            drawing:drawLayer('ground', camera, {x = offsetX, ysort = ysort})
        end})
    )");
    const auto groundSprites = [&](const std::string& setup) {
        fixture.runLua(setup);
        fixture.frames(1);
        EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
        return fixture.lua("return graphics2d.stats().sprites");
    };
    // clang-format on

    // The render target shows 64 units around the camera, so the ground far to its left is culled, while the wide world canvas still sees it.
    EXPECT_EQ(groundSprites("canvas = 'target' offsetX = 0 camera.position = {600, 24}"), "0");
    EXPECT_EQ(groundSprites("canvas = 'world'"), "11");
    EXPECT_EQ(groundSprites("canvas = 'target' offsetX = 600 camera.position = {632, 24}"), "11");
    EXPECT_EQ(groundSprites("canvas = 'world' offsetX = 3000"), "0");
    EXPECT_EQ(groundSprites("canvas = 'world' offsetX = 0 ysort = true"), "11");
    EXPECT_NE(fixture.lua("drawing:drawLayer('ground', camera, {ysort = 1})").find("The option \"ysort\""), std::string::npos);
}

} // namespace haylen::lua::graphics2d
