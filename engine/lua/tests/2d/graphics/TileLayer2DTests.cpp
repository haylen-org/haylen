#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/TileLayer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/FrameRenderer.hpp"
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

    [[nodiscard]] haylen::graphics2d::TileLayer2D makeLayer(int chunkSize) {
        haylen::assets::Manager& assets = fixture.engine().getAssets();
        haylen::graphics2d::TileLayer2D layer({assets.load<haylen::graphics::Texture>("texture", "tiles.png"), assets.load<haylen::graphics::Texture>("texture", "props.png")}, {.cellSize = {16.0F, 16.0F}, .chunkSize = chunkSize});
        layer.defineFrame(1, {.texture = 0, .source = {0.0F, 0.0F, 16.0F, 16.0F}});
        layer.defineFrame(2, {.texture = 0, .source = {16.0F, 0.0F, 16.0F, 16.0F}});
        layer.defineFrame(3, {.texture = 1, .source = {0.0F, 0.0F, 32.0F, 32.0F}, .offset = {0.0F, -16.0F}});
        return layer;
    }

    test::LuaFixture fixture;
};

TEST_F(TileLayer2DTest, KeepsSparseChunksAndBakesOnlyChangedOnes) {
    haylen::graphics2d::TileLayer2D layer = makeLayer(4);
    layer.setCell(0, 0, 1);
    layer.setCell(-1, -1, 2);
    layer.setCell(-5, 9, 3);
    EXPECT_EQ(layer.getChunkCount(), 3U);
    EXPECT_EQ(layer.getCell(-1, -1), 2);
    EXPECT_EQ(layer.getCell(-5, 9), 3);
    EXPECT_EQ(layer.getCell(1000, -1000), 0);

    // A rectangle that crosses chunks writes each of its cells, and an empty chunk goes away.
    const std::vector<float> ids{1.0F, 2.0F, 0.0F, 3.0F, 3.0F, 1.0F};
    layer.setCells(2, 2, 3, ids);
    EXPECT_EQ(layer.getCell(4, 2), 0);
    EXPECT_EQ(layer.getCell(4, 3), 1);
    EXPECT_EQ(layer.getChunkCount(), 4U);
    layer.setCell(-5, 9, 0);
    EXPECT_EQ(layer.getChunkCount(), 3U);

    haylen::graphics2d::Camera2D camera;
    camera.anchor = haylen::graphics2d::Camera2D::Anchor::TopLeft;
    camera.position = {-64.0F, -64.0F};
    // clang-format off
    const auto draw = [&](haylen::math::Vec2 offset) {
        return test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
            engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
            layer.draw(engine.getService<haylen::graphics2d::Renderer2D>(), {}, offset);
        });
    };
    // clang-format on

    // The chunks bake on their first draw into one batch for each texture they use.
    const haylen::graphics2d::Renderer2D::Stats stats = draw({});
    EXPECT_EQ(stats.sprites, 7U);
    EXPECT_EQ(layer.getBatchCount(), 4U);

    // Redefining a frame bakes the chunks that show it, here with every sprite of the chunk that used both textures on one.
    layer.defineFrame(3, {.texture = 0, .source = {32.0F, 0.0F, 16.0F, 16.0F}});
    EXPECT_EQ(draw({}).sprites, 7U);
    EXPECT_EQ(layer.getBatchCount(), 3U);

    // An offset moves the chunks out of view, and nothing outside it draws.
    EXPECT_EQ(draw({100000.0F, 0.0F}).sprites, 0U);

    layer.clear();
    EXPECT_EQ(layer.getChunkCount(), 0U);
    EXPECT_EQ(draw({}).sprites, 0U);
}

TEST_F(TileLayer2DTest, DrawsOnlyTheChunksInViewWithoutAllocating) {
    haylen::graphics2d::TileLayer2D layer = makeLayer(16);
    std::vector<float> ids(256UL * 256UL, 1.0F);
    layer.setCells(0, 0, 256, ids);
    EXPECT_EQ(layer.getChunkCount(), 256U);

    haylen::graphics2d::Camera2D camera;
    camera.anchor = haylen::graphics2d::Camera2D::Anchor::TopLeft;
    std::size_t inside = 0;
    // clang-format off
    fixture.engine().getService<haylen::core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
        const haylen::math::Rect2D view = engine.getService<haylen::graphics2d::Renderer2D>().getCanvasBounds();
        inside = 0;
        for (int row = 0; row < 16; ++row) {
            for (int column = 0; column < 16; ++column) {
                inside += view.intersects({static_cast<float>(column) * 256.0F, static_cast<float>(row) * 256.0F, 256.0F, 256.0F}) ? 1U : 0U;
            }
        }

        layer.draw(engine.getService<haylen::graphics2d::Renderer2D>());
    }));
    // clang-format on
    fixture.frames(3);
    EXPECT_GT(inside, 0U);
    EXPECT_LT(inside, 256U);
    EXPECT_EQ(fixture.engine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites, inside * 256U);
    EXPECT_EQ(layer.getBatchCount(), inside);

    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

// A layer drawn small shows more of its chunks, one moved by a transform shows the chunks that the transform brings into the view, and a clip leaves out the chunks outside it.
TEST_F(TileLayer2DTest, DrawsTheChunksThatATransformAndAClipShow) {
    haylen::graphics2d::TileLayer2D layer = makeLayer(1);
    layer.setCells(0, 0, 2000, std::vector<float>(2000, 1.0F));
    haylen::graphics2d::Camera2D camera;
    camera.anchor = haylen::graphics2d::Camera2D::Anchor::TopLeft;
    float width = 0.0F;
    // clang-format off
    const auto draw = [&](const haylen::math::Transform2D& transform, const haylen::math::Rect2D& clip) {
        return test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);
            width = renderer.getCanvasBounds().width;
            renderer.pushTransform(transform);
            renderer.pushClip(clip);
            layer.draw(renderer);
        }).sprites;
    };
    // clang-format on
    const haylen::math::Rect2D open{-1.0e6F, -1.0e6F, 2.0e6F, 2.0e6F};
    const std::size_t plain = draw({}, open);
    EXPECT_EQ(plain, static_cast<std::size_t>(std::ceil(width / 16.0F)));
    EXPECT_EQ(draw(haylen::math::Transform2D::scaling({0.25F, 0.25F}), open), static_cast<std::size_t>(std::ceil(width / 4.0F)));

    // The widest frame reaches 16 units past its cell, so the chunk left of the view draws too.
    EXPECT_EQ(draw(haylen::math::Transform2D::translation({-16000.0F, 0.0F}), open), plain + 1U);
    EXPECT_EQ(draw({}, {0.0F, 0.0F, 64.0F, 16.0F}), 4U);
    EXPECT_EQ(draw(haylen::math::Transform2D::scaling({0.0F, 0.0F}), open), 0U);
}

// The frame 3 stands 32 units tall on its cell of 16, so its top shows while its chunk still lies below the view.
TEST_F(TileLayer2DTest, DrawsTheFramesThatReachIntoTheViewFromTheirChunk) {
    haylen::graphics2d::TileLayer2D layer = makeLayer(4);
    layer.setCell(0, 0, 3);
    haylen::graphics2d::Camera2D camera;
    camera.anchor = haylen::graphics2d::Camera2D::Anchor::TopLeft;
    // clang-format off
    const auto drawBelow = [&](float distance) {
        return test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(camera);
            layer.draw(renderer, {}, {0.0F, renderer.getCanvasBounds().getBottom() + distance});
        }).sprites;
    };
    // clang-format on
    EXPECT_EQ(drawBelow(8.0F), 1U);
    EXPECT_EQ(drawBelow(24.0F), 0U);
}

TEST_F(TileLayer2DTest, DrawsFramesAtTheirSizeOrTheSizeOfTheirSource) {
    haylen::graphics2d::TileLayer2D layer = makeLayer(4);
    layer.defineFrame(4, {.source = {0.0F, 0.0F, 16.0F, 16.0F}, .size = {40.0F, 24.0F}});
    layer.setCell(0, 0, 1);
    layer.setCell(1, 0, 4);
    haylen::graphics2d::Camera2D camera;
    camera.anchor = haylen::graphics2d::Camera2D::Anchor::TopLeft;
    std::vector<haylen::math::Vec2> sizes;
    // clang-format off
    test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Renderer2D>().beginWorld(camera);
        layer.draw(engine.getService<haylen::graphics2d::Renderer2D>());
        sizes.clear();
        engine.getService<haylen::graphics2d::Renderer2D>().visitDrawn([&sizes](const haylen::graphics2d::Renderer2D::Drawn& drawn) { sizes.push_back(drawn.corners[2] - drawn.corners[0]); });
    });
    // clang-format on
    // The chunk bakes into one batch, which reaches from the 16 unit tile of the first cell to the end of the 40 by 24 unit frame of the second.
    ASSERT_EQ(sizes.size(), 1U);
    EXPECT_EQ(sizes[0], haylen::math::Vec2(56.0F, 24.0F));
}

TEST_F(TileLayer2DTest, KeepsTheCellsAtTheEndsOfTheIntegerRangeAndTheIdsOfARectangleInRange) {
    haylen::graphics2d::TileLayer2D layer = makeLayer(3);
    const int lowest = std::numeric_limits<int>::min();
    const int highest = std::numeric_limits<int>::max();
    layer.setCell(lowest, lowest, 1);
    layer.setCell(highest, highest, 2);
    EXPECT_EQ(layer.getCell(lowest, lowest), 1);
    EXPECT_EQ(layer.getCell(highest, highest), 2);
    EXPECT_EQ(layer.getCell(lowest + 1, lowest), 0);
    EXPECT_EQ(layer.getChunkCount(), 2U);

    // clang-format off
    const auto failure = [&layer](int column, int width, std::vector<float> ids) {
        try {
            layer.setCells(column, 0, width, ids);
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string("no error");
    };
    // clang-format on
    EXPECT_EQ(failure(0, 1, {std::numeric_limits<float>::quiet_NaN()}), "The frames of a rectangle of a tile layer are whole numbers from 0 to 1048576.");
    EXPECT_EQ(failure(0, 1, {1.5F}), "The frames of a rectangle of a tile layer are whole numbers from 0 to 1048576.");
    EXPECT_EQ(failure(0, 1, {-1.0F}), "The frames of a rectangle of a tile layer are whole numbers from 0 to 1048576.");
    EXPECT_EQ(failure(highest, 2, {1.0F, 1.0F}), "A rectangle of a tile layer reaches past the cell 2147483647.");
    EXPECT_EQ(failure(highest - 1, 2, {1.0F, 1.0F}), "no error");

    // A rectangle that holds a frame the layer lacks changes none of its cells.
    EXPECT_EQ(failure(40, 2, {1.0F, 9.0F}), "The tile layer has no frame 9.");
    EXPECT_EQ(layer.getCell(40, 0), 0);
}

TEST_F(TileLayer2DTest, RejectsBrokenFramesAndOptions) {
    haylen::assets::Manager& assets = fixture.engine().getAssets();
    EXPECT_THROW(haylen::graphics2d::TileLayer2D({}, {}), std::invalid_argument);
    EXPECT_THROW(haylen::graphics2d::TileLayer2D({assets.load<haylen::graphics::Texture>("texture", "tiles.png")}, {.chunkSize = 0}), std::invalid_argument);
    EXPECT_THROW(haylen::graphics2d::TileLayer2D({assets.load<haylen::graphics::Texture>("texture", "tiles.png")}, {.cellSize = {0.0F, 16.0F}}), std::invalid_argument);

    haylen::graphics2d::TileLayer2D layer = makeLayer(8);
    EXPECT_THROW(layer.defineFrame(0, {}), std::invalid_argument);
    EXPECT_THROW(layer.defineFrame(haylen::graphics2d::TileLayer2D::kMaxFrame + 1, {}), std::invalid_argument);
    EXPECT_THROW(layer.defineFrame(4, {.texture = 2}), std::invalid_argument);
    EXPECT_THROW(layer.defineFrame(4, {}), std::invalid_argument);
    EXPECT_THROW(layer.defineFrame(4, {.source = {0.0F, 0.0F, 16.0F, 16.0F}, .offset = {0.0F, std::numeric_limits<float>::quiet_NaN()}}), std::invalid_argument);
    EXPECT_THROW(layer.setCell(0, 0, 9), std::invalid_argument);
    const std::vector<float> ids{1.0F, 1.0F, 1.0F};
    EXPECT_THROW(layer.setCells(0, 0, 2, ids), std::invalid_argument);
}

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
