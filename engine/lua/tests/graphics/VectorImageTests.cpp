#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Color.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics {

class VectorImageTest : public ::testing::Test {
  protected:
    // A view box of 20 by 10 units drawn into a document 40 by 20 pixels wide, with a red square on the left.
    static constexpr const char* kIcon = R"(<svg xmlns="http://www.w3.org/2000/svg" width="40" height="20" viewBox="0 0 20 10"><rect width="8" height="8" fill="#FF0000"/></svg>)";
};

// Lua takes the areas of a vector image as tables with their color and their outlines.
TEST_F(VectorImageTest, GivesTheAreasOfEachColorToLua) {
    test::LuaFixture fixture;
    fixture.runLua(R"(areas = require('haylen.graphics').newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10"><rect width="10" height="5" fill="#00FF00"/></svg>'):areas())");
    EXPECT_EQ(fixture.lua("return #areas .. ' ' .. areas[1].color.g .. ' ' .. require('haylen.math').polygon.area(areas[1].outlines)"), "1 1.0 50.0");
}

TEST_F(VectorImageTest, LoadsAndRasterizesFromLua) {
    test::LuaFixture fixture({{"content/icons/icon.svg", kIcon}});
    fixture.runLua("assets = require('haylen.assets') graphics = require('haylen.graphics') icon = assets.vectorImage('icons/icon.svg')");
    EXPECT_EQ(fixture.lua("return icon.width .. ' ' .. icon.height .. ' ' .. tostring(icon == assets.load('icons/icon.svg')) .. ' ' .. assets.typeForPath('icons/icon.svg')"), "40.0 20.0 true vectorImage");
    EXPECT_EQ(fixture.lua("return graphics.newVectorImage('<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 8 4\"/>').width"), "8.0");
    EXPECT_NE(fixture.lua("return graphics.newVectorImage('nothing')").find("it is not a file of a format of vector images"), std::string::npos);

    // clang-format off
    fixture.runLua(R"(
        async = require('async')
        async.spawn(function()
            local texture = icon:rasterizeAsync(0.5):await()
            rasterized = texture.width .. ' ' .. texture.height .. ' ' .. texture.filter
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return rasterized") != "nil"; }));
    EXPECT_EQ(fixture.lua("return rasterized"), "20 10 linear");
    EXPECT_NE(fixture.lua("return icon:rasterizeAsync(0)").find("A vector image rasterizes at a positive scale"), std::string::npos);
    EXPECT_NE(fixture.lua("return icon:rasterizeAsync(1000)").find("fits the maximum texture size"), std::string::npos);
}

// A raster into an image needs no graphics device, so its pixels and its PNG file come from the task pool alone.
TEST_F(VectorImageTest, RasterizesIntoAnImageFromLua) {
    test::LuaFixture fixture({{"content/icons/icon.svg", kIcon}});
    // clang-format off
    fixture.runLua(R"(
        local icon = require('haylen.assets').vectorImage('icons/icon.svg')
        require('async').spawn(function()
            local image = icon:rasterizeImageAsync(2):await()
            local red = image:pixel(10, 10)
            local png = image:encodePngAsync():await()
            rasterized = image.width .. ' ' .. image.height .. ' ' .. red.r .. ' ' .. red.g .. ' ' .. png:sub(2, 4)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return rasterized") != "nil"; }));
    EXPECT_EQ(fixture.lua("return rasterized"), "80 40 1.0 0.0 PNG");
    EXPECT_NE(fixture.lua("return require('haylen.assets').vectorImage('icons/icon.svg'):rasterizeImageAsync(0)").find("A vector image rasterizes into an image at a positive scale whose raster has at most 16384 pixels on a side."), std::string::npos);
    EXPECT_NE(fixture.lua("return require('haylen.assets').vectorImage('icons/icon.svg'):rasterizeImageAsync(1000)").find("at most 16384 pixels"), std::string::npos);
}

// A raster whose texture finds no room on the device rejects its promise, so the coroutine that waits for it goes on.
TEST_F(VectorImageTest, RejectsARasterWithoutRoomForItsTexture) {
    test::LuaFixture fixture({{"content/icons/icon.svg", kIcon}});
    fixture.frames(2);
    haylen::graphics::Device& device = fixture.engine().getGraphics();
    std::vector<haylen::graphics::Texture> textures;
    std::string full;
    try {
        while (textures.size() <= static_cast<std::size_t>(haylen::gpu::NullDevice::kImagePoolSize)) {
            textures.push_back(device.createTexture(haylen::graphics::Image(1, 1, haylen::math::Color::white())));
        }
    } catch (const std::runtime_error& error) {
        full = error.what();
    }

    ASSERT_NE(full.find("no room for another texture"), std::string::npos) << "The pool of textures must be full before the raster.";

    // clang-format off
    fixture.runLua(R"(
        local icon = require('haylen.assets').vectorImage('icons/icon.svg')
        require('async').spawn(function()
            local texture, error = icon:rasterizeAsync(0.5):await()
            failed = tostring(texture) .. ' ' .. tostring(error)
        end)
    )");
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.lua("return failed") != "nil"; }));
    EXPECT_EQ(fixture.lua("return failed"), "nil The graphics device has no room for another texture. At most 4096 textures and render targets can exist at once.");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics
