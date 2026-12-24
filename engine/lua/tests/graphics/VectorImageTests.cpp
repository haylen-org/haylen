#include <gtest/gtest.h>

#include <cstddef>
#include <stdexcept>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "support/AllocationTracker.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::graphics {

class VectorImageTest : public ::testing::Test {
  protected:
    // A view box of 20 by 10 units drawn into a document 40 by 20 pixels wide: a red square on the left, a stroked circle in the color of the draw on the right, and a gradient bar along the bottom inside a moved group.
    // clang-format off
    static constexpr const char* kIcon = R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="40" height="20" viewBox="0 0 20 10">
        <defs><linearGradient id="fade"><stop offset="0" stop-color="#0000FF"/><stop offset="1" stop-color="#00FF00"/></linearGradient></defs>
        <rect x="0" y="0" width="8" height="8" fill="#FF0000"/>
        <circle cx="15" cy="4" r="3" fill="none" stroke="currentColor" stroke-width="1.5"/>
        <g transform="translate(0 8)"><rect x="0" y="0" width="20" height="2" fill="url(#fade)"/></g>
    </svg>)svg";
    // clang-format on

    [[nodiscard]] static haylen::graphics::VectorImage parse(const char* text) {
        return haylen::graphics::VectorFormats().open(test::TestFiles::bytes(text));
    }
};

TEST_F(VectorImageTest, ReadsTheSizeOfTheDocument) {
    const haylen::graphics::VectorImage image = parse(kIcon);
    EXPECT_TRUE(image.isValid());
    EXPECT_EQ(image.getSize(), haylen::math::Vec2(40.0F, 20.0F));
    EXPECT_NE(image.getId(), parse(kIcon).getId());
    EXPECT_EQ(parse(R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 12"><path d="M0 0h24v12z"/></svg>)").getSize(), haylen::math::Vec2(24.0F, 12.0F));
    EXPECT_EQ(haylen::graphics::VectorImage::getRasterSize({40.0F, 20.0F}, 0.33F), std::make_pair(14, 7));
}

// Each color keeps what no later shape covers, inside the view box, with the holes of the even-odd rule, the mean of a gradient and the dashes of a stroke.
TEST_F(VectorImageTest, ReadsTheAreasThatEachColorShows) {
    using Areas = std::vector<haylen::graphics::VectorImage::Area>;
    const Areas covered = parse(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><rect x="-50" width="150" height="100" fill="#FF0000"/><rect x="10" y="10" width="20" height="20" fill="#0000FF"/><rect x="50" y="10" width="20" height="20" fill="#0000FF" fill-opacity="0.5"/></svg>)svg").getAreas();
    ASSERT_EQ(covered.size(), 3U);
    EXPECT_EQ(covered[0].color, (haylen::math::Color{1.0F, 0.0F, 0.0F, 1.0F}));
    EXPECT_NEAR(haylen::math::Polygon2D::getArea(covered[0].outlines), 9200.0F, 1.0F);
    EXPECT_NEAR(haylen::math::Polygon2D::getArea(covered[1].outlines), 400.0F, 0.5F);
    EXPECT_NEAR(covered[2].color.a, 0.5F, 0.01F);

    const Areas ring = parse(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><path fill-rule="evenodd" d="M10 10H90V90H10Z M30 30H70V70H30Z"/></svg>)svg").getAreas();
    ASSERT_EQ(ring.size(), 1U);
    EXPECT_NEAR(haylen::math::Polygon2D::getArea(ring[0].outlines), 4800.0F, 1.0F);

    const Areas dashes = parse(R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><path d="M10 50H90" fill="none" stroke="#00FF00" stroke-width="10" stroke-dasharray="10 10"/></svg>)svg").getAreas();
    ASSERT_EQ(dashes.size(), 1U);
    EXPECT_EQ(dashes[0].outlines.size(), 4U);
    EXPECT_NEAR(haylen::math::Polygon2D::getArea(dashes[0].outlines), 400.0F, 1.0F);

    // The bar of the icon blends from blue to green, whose mean is half of each.
    const Areas icon = parse(kIcon).getAreas();
    ASSERT_EQ(icon.size(), 3U);
    EXPECT_NEAR(icon[2].color.g, 0.5F, 0.01F);
    EXPECT_NEAR(icon[2].color.b, 0.5F, 0.01F);
    EXPECT_THROW(static_cast<void>(parse(kIcon).getAreas(-1.0F)), std::invalid_argument);

    test::LuaFixture fixture;
    fixture.runLua(R"(areas = require('haylen.graphics').newVectorImage('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 10 10"><rect width="10" height="5" fill="#00FF00"/></svg>'):areas())");
    EXPECT_EQ(fixture.lua("return #areas .. ' ' .. areas[1].color.g .. ' ' .. require('haylen.math').polygon.area(areas[1].outlines)"), "1 1.0 50.0");
}

TEST_F(VectorImageTest, RefusesARasterWithASideTooLongBeforeAllocatingIt) {
    const haylen::graphics::VectorImage huge = parse(R"(<svg xmlns="http://www.w3.org/2000/svg" width="1e30" height="10"/>)");
    test::AllocationTracker tracker;
    EXPECT_THROW(static_cast<void>(huge.rasterize(1.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(parse(kIcon).rasterize(1000.0F)), std::invalid_argument);
    EXPECT_LT(tracker.getLargest(), 1024U);
}

TEST_F(VectorImageTest, RasterizesFillsStrokesGradientsAndGroupsAtAScale) {
    const haylen::graphics::Image raster = parse(kIcon).rasterize(2.0F);
    ASSERT_EQ(raster.getWidth(), 80);
    ASSERT_EQ(raster.getHeight(), 40);

    // Every unit of the view box covers four pixels at a scale of 2.
    EXPECT_EQ(raster.getPixel(10, 10), haylen::math::Color::fromHex(0xFF0000FFU));
    EXPECT_EQ(raster.getPixel(60, 4), haylen::math::Color::white());
    EXPECT_EQ(raster.getPixel(60, 16).a, 0.0F);
    const haylen::math::Color left = raster.getPixel(2, 36);
    const haylen::math::Color right = raster.getPixel(77, 36);
    EXPECT_GT(left.b, 0.8F);
    EXPECT_GT(right.g, 0.8F);
    EXPECT_EQ(raster.getPixel(40, 30).a, 0.0F);
}

// A gradient lays itself out in the bounding box of its shape by default, where coordinates without units and percentages are fractions of the box and the gradient transform turns the unit square before the box stretches it.
TEST_F(VectorImageTest, LaysGradientsOutInTheBoundingBoxOfTheirShape) {
    // clang-format off
    const haylen::graphics::Image raster = parse(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="100" height="40">
        <defs>
            <linearGradient id="across" x1="0" y1="0" x2="1" y2="0"><stop offset="0" stop-color="#0000FF"/><stop offset="1" stop-color="#00FF00"/></linearGradient>
            <linearGradient id="percent" x1="0%" y1="0%" x2="100%" y2="0%"><stop offset="0" stop-color="#0000FF"/><stop offset="1" stop-color="#00FF00"/></linearGradient>
            <linearGradient id="turned" gradientTransform="rotate(90 0.5 0.5)"><stop offset="0" stop-color="#0000FF"/><stop offset="1" stop-color="#00FF00"/></linearGradient>
            <radialGradient id="glow" cx="0.5" cy="0.5" r="0.5"><stop offset="0" stop-color="#FF0000"/><stop offset="1" stop-color="#0000FF"/></radialGradient>
        </defs>
        <rect x="20" y="0" width="20" height="10" fill="url(#across)"/>
        <rect x="60" y="0" width="20" height="10" fill="url(#percent)"/>
        <rect x="0" y="20" width="20" height="20" fill="url(#turned)"/>
        <rect x="40" y="20" width="60" height="20" fill="url(#glow)"/>
    </svg>)svg")
                                               .rasterize(1.0F);
    // clang-format on
    for (const int left : {20, 60}) {
        EXPECT_GT(raster.getPixel(left, 5).b, 0.9F) << "x " << left;
        EXPECT_GT(raster.getPixel(left + 19, 5).g, 0.9F) << "x " << left;
        EXPECT_NEAR(raster.getPixel(left + 10, 5).g, 0.5F, 0.1F) << "x " << left;
    }

    EXPECT_GT(raster.getPixel(10, 20).b, 0.9F);
    EXPECT_GT(raster.getPixel(10, 39).g, 0.9F);

    // The circle of the radial gradient stretches into an ellipse that touches the four sides of its wide box.
    EXPECT_GT(raster.getPixel(70, 30).r, 0.9F);
    EXPECT_GT(raster.getPixel(41, 30).b, 0.9F);
    EXPECT_GT(raster.getPixel(70, 20).b, 0.9F);
    EXPECT_NEAR(raster.getPixel(55, 30).r, 0.5F, 0.1F);
}

// A drawing program leaves hidden shapes in documents, such as the background of a logo, which stay hidden like the shapes that display none.
TEST_F(VectorImageTest, LeavesOutTheShapesThatAreHidden) {
    // clang-format off
    const haylen::graphics::Image raster = parse(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="40" height="10">
        <rect x="0" y="0" width="40" height="10" fill="#FFFFFF" visibility="hidden"/>
        <rect x="10" y="0" width="10" height="10" fill="#FFFFFF" style="visibility: collapse"/>
        <g display="none"><rect x="20" y="0" width="10" height="10" fill="#FFFFFF"/></g>
        <g display="none"><rect x="20" y="0" width="10" height="10" fill="#FFFFFF" visibility="visible"/></g>
        <g visibility="hidden"><rect x="30" y="0" width="5" height="10" fill="#FFFFFF"/><rect x="35" y="0" width="5" height="10" fill="#FF0000" visibility="visible"/></g>
        <rect x="0" y="0" width="5" height="10" fill="#FF0000"/>
    </svg>)svg")
                                               .rasterize(1.0F);
    // clang-format on
    EXPECT_EQ(raster.getPixel(2, 5), haylen::math::Color::fromHex(0xFF0000FFU));
    EXPECT_EQ(raster.getPixel(37, 5), haylen::math::Color::fromHex(0xFF0000FFU));

    for (const int x : {8, 15, 25, 32}) {
        EXPECT_EQ(raster.getPixel(x, 5).a, 0.0F) << "x " << x;
    }
}

TEST_F(VectorImageTest, ReadsStylesWithEmptyDeclarations) {
    // clang-format off
    const haylen::graphics::Image raster = parse(R"svg(<svg xmlns="http://www.w3.org/2000/svg" width="20" height="10">
        <style>.blank{ } .red{ ; fill: #FF0000 ; }</style>
        <rect x="0" y="0" width="10" height="10" class="blank red"/>
        <rect x="10" y="0" width="10" height="10" style=" ; fill : #00FF00 ;; "/>
    </svg>)svg")
                                               .rasterize(1.0F);
    // clang-format on
    EXPECT_EQ(raster.getPixel(5, 5), haylen::math::Color::fromHex(0xFF0000FFU));
    EXPECT_EQ(raster.getPixel(15, 5), haylen::math::Color::fromHex(0x00FF00FFU));
}

TEST_F(VectorImageTest, RejectsDocumentsWithoutASize) {
    // clang-format off
    const auto fail = [](const char* document) {
        try {
            static_cast<void>(parse(document));
        } catch (const std::runtime_error& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on

    EXPECT_EQ(fail("not an svg document"), "The image is damaged, or it is not a file of a format of vector images that the engine or a plugin reads, which are .svg.");
    EXPECT_EQ(fail(R"(<svg xmlns="http://www.w3.org/2000/svg"></svg>)"), "The image is not an SVG document with a size. Give its root element a view box, or a width and a height.");

    // A document that names no size takes the size of what it draws.
    EXPECT_EQ(parse(R"(<svg xmlns="http://www.w3.org/2000/svg"><rect x="2" width="4" height="3"/></svg>)").getSize(), haylen::math::Vec2(4.0F, 3.0F));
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
