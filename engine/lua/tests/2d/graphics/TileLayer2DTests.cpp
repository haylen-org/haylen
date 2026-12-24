#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics2d {

class TileLayer2DTest : public ::testing::Test {
  protected:
    TileLayer2DTest() : fixture({{"content/tiles.png", png(64, 32)}, {"content/props.png", png(32, 32)}}) {}

    [[nodiscard]] static std::string png(int width, int height) {
        const std::vector<std::uint8_t> bytes = test::TestFiles::pngImage(width, height, 0xFFFFFFFFU);
        return {bytes.begin(), bytes.end()};
    }

    test::LuaFixture fixture;
};

TEST_F(TileLayer2DTest, BuildsLayersFromLua) {
    // clang-format off
    fixture.runLua(R"(
        graphics2d = require('haylen.graphics2d')
        collections = require('haylen.collections')
        assets = require('haylen.assets')
        camera = graphics2d.newCamera()
        camera.anchor = 'topLeft'
        layer = graphics2d.newTileLayer({assets.texture('tiles.png'), assets.texture('props.png')}, {cellWidth = 16, cellHeight = 16, chunkSize = 8})
        layer:defineFrame(1, {source = {0, 0, 16, 16}, width = 16, height = 16})
        layer:defineFrame(2, {texture = 2, source = {0, 0, 32, 32}, offsetY = -16})
        local ids = collections.newFloatBuffer(20, 1)
        ids[3] = 2
        layer:setCells(-2, 0, 10, ids)
        layer:setCell(300, 300, 2)
        require('haylen.scene').push({render = function()
            graphics2d.beginWorld(camera)
            layer:draw({layer = 1}, 32, 0)
        end})
    )");
    // clang-format on
    fixture.frames(1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.lua("return layer:cell(0, 0) .. ' ' .. layer:cell(-2, 1) .. ' ' .. layer:cell(300, 300) .. ' ' .. layer.chunkCount .. ' ' .. layer.batchCount"), "2 1 2 3 3");
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, 20U);

    fixture.runLua("layer:clear()");
    EXPECT_EQ(fixture.lua("return layer.chunkCount .. ' ' .. layer:cell(0, 0)"), "0 0");
    EXPECT_NE(fixture.lua("layer:defineFrame(1, {source = {0, 0, 16, 16}, flip = true})").find("Unknown option \"flip\"."), std::string::npos);
    EXPECT_NE(fixture.lua("layer:defineFrame(3, {texture = 0})").find("textures are numbered from one"), std::string::npos);
    EXPECT_NE(fixture.lua("layer:setCell(0, 0, 7)").find("The tile layer has no frame 7."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newTileLayer({}, {})").find("A tile layer needs at least one texture."), std::string::npos);
    EXPECT_NE(fixture.lua("graphics2d.newTileLayer(assets.texture('tiles.png'), {size = 4})").find("Unknown option \"size\"."), std::string::npos);
}

} // namespace haylen::lua::graphics2d
