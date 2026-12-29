#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/graphics/StaticBatchResource2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/TileMapRenderer2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/MapWriter2D.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"
#include "support/TiledHelper.hpp"
#include "support/TiledMaps.hpp"

namespace haylen::graphics2d {

TEST(TileMapRenderer2DTest, LoadsDrawsAndAnimatesMaps) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    assets::Manager& assets = fixture.engine().getAssets();
    const auto data = assets.load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj");
    EXPECT_EQ(data->tilesets[0].tileset->texture, assets.load<graphics::Texture>("texture", "maps/images/terrain.png", {{"mipmaps", false}})) << "Tiles that touch each other keep no smaller copies, which would mix their colors.";
    EXPECT_EQ(assets.load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj", {{"mipmaps", true}})->tilesets[0].tileset->texture, assets.load<graphics::Texture>("texture", "maps/images/terrain.png"));
    EXPECT_TRUE(test::TiledHelper::layer(*data, "sky").texture.isValid());
    EXPECT_NE(test::TiledHelper::layer(*data, "sky").texture, assets.load<graphics::Texture>("texture", "maps/backgrounds/sky.png")) << "Keyed images stay private.";

    const auto map = std::make_shared<tiled::Map2D>(*data);
    TileMapRenderer2D drawing(map, fixture.engine().getService<text::FontLibrary>().getDefaultFamily());
    // clang-format off
    const auto render = [&](const TileMapRenderer2D::View& view) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
            drawing.draw(engine.getService<graphics2d::Renderer2D>(), view);
        }));
        fixture.frames(1);
        return fixture.engine().getService<graphics2d::Renderer2D>().getStats();
    };
    // clang-format on

    // Eleven ground tiles, two decor tiles, one nested tile, three tile objects, eight sky copies, and two glyphs of text with the lines under and through them.
    const TileMapRenderer2D::View view{.center = {32.0F, 24.0F}, .visible = math::Rect2D{0.0F, 0.0F, 64.0F, 48.0F}};
    const Renderer2D::Stats all = render(view);
    EXPECT_EQ(all.sprites, 29U);

    map->setLayerVisible("ground", false);
    EXPECT_EQ(render(view).sprites, 18U);
    map->setLayerVisible("ground", true);

    EXPECT_EQ(map->getTile("ground", 0, 1), 3U);
    map->setTile("ground", 0, 1, 1);
    EXPECT_EQ(map->getTile("ground", 0, 1), 1U);
    map->setTile("ground", 0, 1, 0);
    drawing.update(0.15F);
    const Renderer2D::Stats culled = render({.center = {1000.0F, 1000.0F}, .visible = math::Rect2D{900.0F, 900.0F, 10.0F, 10.0F}});
    EXPECT_LT(culled.sprites, all.sprites);

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
        drawing.drawLayer(engine.getService<graphics2d::Renderer2D>(), "inner", {});
        drawing.drawLayer(engine.getService<graphics2d::Renderer2D>(), "things", {});
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    EXPECT_THROW(drawing.drawLayer(fixture.engine().getService<graphics2d::Renderer2D>(), "missing", {}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(assets.load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj", {{"scale", 2}})), haylen::assets::LoadError);
}

TEST(TileMapRenderer2DTest, DrawsTheSameMapAgainWithoutAllocating) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"), fixture.engine().getService<text::FontLibrary>().getDefaultFamily());
    const TileMapRenderer2D::View view{.center = {32.0F, 24.0F}, .visible = math::Rect2D{0.0F, 0.0F, 64.0F, 48.0F}};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
        drawing.draw(engine.getService<graphics2d::Renderer2D>(), view);
    }));
    // clang-format on
    fixture.frames(3);

    // The sky repeats across the view, and its copies reuse the storage of the frame before.
    const test::AllocationTracker tracker;
    fixture.frames(5);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

TEST(TileMapRenderer2DTest, BakesTheRegionsOfChangedCellsAgain) {
    // The ground is 40 cells wide, which makes two regions across, with one tile on the left and none on the right.
    core::Json document = test::TiledMaps::orthogonalMap();
    document["width"] = 40;
    std::vector<std::uint32_t> ground(120, 0);
    ground[0] = 5;
    document["layers"] = core::Json::array({{{"id", 1}, {"name", "ground"}, {"type", "tilelayer"}, {"width", 40}, {"height", 3}, {"data", ground}}});
    std::map<std::string, std::string> files = test::TiledMaps::packageFiles();
    files["content/maps/island.tmj"] = document.dump();
    test::EngineFixture fixture(files);
    const auto map = std::make_shared<tiled::Map2D>(*fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    TileMapRenderer2D drawing(map);
    // clang-format off
    const auto sprites = [&](const TileMapRenderer2D::View& view, bool ySort) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
            drawing.drawLayer(engine.getService<graphics2d::Renderer2D>(), "ground", view, {.ySort = ySort});
        }));
        fixture.frames(1);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        return fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites;
    };
    // clang-format on

    // A tile in an empty region makes a region that culling finds, and emptying it again removes the region, in both kinds of cache.
    const TileMapRenderer2D::View right{.center = {570.0F, 24.0F}, .visible = math::Rect2D{520.0F, 0.0F, 100.0F, 48.0F}};
    for (const bool ySort : {false, true}) {
        EXPECT_EQ(sprites({}, ySort), 1U);
        map->setTile("ground", 35, 2, 5);
        EXPECT_EQ(sprites({}, ySort), 2U);
        EXPECT_EQ(sprites(right, ySort), 1U);
        map->setTile("ground", 1, 0, 5);
        EXPECT_EQ(sprites({}, ySort), 3U);
        map->setTile("ground", 35, 2, 0);
        EXPECT_EQ(sprites(right, ySort), 0U);
        map->setTile("ground", 1, 0, 0);
        EXPECT_EQ(sprites({}, ySort), 1U);
    }
}

// A large map opens at the cost of what the view shows. Wherever the view goes then, it shows what a map shows whose blocks all baked before, in every orientation, with tiles as tall as two cells and turned ones.
TEST(TileMapRenderer2DTest, BakesTheBlocksThatComeIntoViewAlone) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    const auto loaded = fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj");
    using Orientation = tiled::Map2D::Orientation;
    for (const Orientation orientation : {Orientation::Orthogonal, Orientation::Isometric, Orientation::Staggered, Orientation::Hexagonal, Orientation::Oblique}) {
        const auto map = std::make_shared<tiled::Map2D>(*loaded);
        map->layers.clear();
        map->orientation = orientation;
        map->width = 128;
        map->height = 128;
        map->tileSize = {16.0F, 8.0F};
        map->skew = {6.0F, 2.0F};
        map->addLayer({.name = "wide", .offset = {5.0F, -3.0F}});
        constexpr std::array<std::uint32_t, 4> kTiles{1U, 100U, 2U | tiled::Map2D::kFlipDiagonal, 3U | tiled::Map2D::kFlipHorizontal};
        for (int cell = 0; cell < 128 * 128; ++cell) {
            map->setTile("wide", cell % 128, cell / 128, kTiles[static_cast<std::size_t>((cell % 128 / 32 + cell / 4096) % 4)]);
        }

        for (const bool ySort : {false, true}) {
            TileMapRenderer2D whole(map);
            TileMapRenderer2D viewed(map);
            // clang-format off
            const auto draw = [&](TileMapRenderer2D& drawing, const TileMapRenderer2D::View& view) {
                return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
                    engine.getService<Renderer2D>().beginWorld(Camera2D{});
                    drawing.draw(engine.getService<Renderer2D>(), view, {.ySort = ySort});
                }).sprites;
            };
            // clang-format on

            const math::Rect2D area = map->getPixelBounds();
            const math::Vec2 middle = map->cellToWorld(48, 48);
            const std::int64_t before = StaticBatchResource2D::counter.getSnapshot().bytes;
            ASSERT_GT(draw(viewed, {.visible = math::Rect2D::fromCenter(middle, {60.0F, 60.0F})}), 0U);
            const std::int64_t opened = StaticBatchResource2D::counter.getSnapshot().bytes - before;
            ASSERT_EQ(draw(whole, {}), 16384U);
            const std::int64_t everything = StaticBatchResource2D::counter.getSnapshot().bytes - before - opened;
            EXPECT_LT(opened * 2, everything);

            for (int place = 0; place < 49; ++place) {
                const math::Vec2 center = area.getMin() + area.getSize() * math::Vec2{static_cast<float>(place % 7) / 6.0F, static_cast<float>(place / 7) / 6.0F};
                const TileMapRenderer2D::View view{.visible = math::Rect2D::fromCenter(center, {60.0F, 60.0F})};
                EXPECT_EQ(draw(viewed, view), draw(whole, view)) << "The orientation " << static_cast<int>(orientation) << " at " << center.x << ", " << center.y << ".";
            }

            // A change out of the view shows once the view comes there.
            const std::size_t all = draw(viewed, {});
            EXPECT_EQ(all, 16384U);
            map->setTile("wide", 127, 127, 0);
            static_cast<void>(draw(viewed, {.visible = math::Rect2D::fromCenter(map->cellToWorld(0, 0), {60.0F, 60.0F})}));
            EXPECT_EQ(draw(viewed, {}), all - 1);
            map->setTile("wide", 127, 127, 1);
        }
    }

    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A view that walks over a map finds the blocks that it reaches baked already, one in each frame, however many layers and blocks come near at once, also when the app draws the layers one by one.
TEST(TileMapRenderer2DTest, BakesOneBlockInAFrameAheadOfAViewThatWalks) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    const auto map = std::make_shared<tiled::Map2D>(*fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    map->layers.clear();
    map->width = 512;
    map->height = 128;
    for (const std::string_view name : {"ground", "plants"}) {
        map->addLayer({.name = std::string(name)});
        map->fill(name, 0, 0, spatial2d::CellGrid2D(512, 128, 0), {.firstGid = 1});
    }

    for (const bool apart : {false, true}) {
        TileMapRenderer2D drawing(map);
        // clang-format off
        const auto draw = [&](float x) {
            const std::uint64_t before = StaticBatchResource2D::counter.getSnapshot().alive;
            static_cast<void>(test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
                engine.getService<Renderer2D>().beginWorld(Camera2D{});
                const TileMapRenderer2D::View view{.visible = math::Rect2D::fromCenter({x, 1024.0F}, {1280.0F, 720.0F})};
                if (apart) {
                    drawing.drawLayer(engine.getService<Renderer2D>(), "ground", view);
                    drawing.drawLayer(engine.getService<Renderer2D>(), "plants", view);
                } else {
                    drawing.draw(engine.getService<Renderer2D>(), view);
                }
            }));
            return StaticBatchResource2D::counter.getSnapshot().alive - before;
        };
        // clang-format on
        EXPECT_GT(draw(800.0F), 1U);
        std::uint64_t baked = 0;
        for (int frame = 1; frame <= 400; ++frame) {
            const std::uint64_t now = draw(800.0F + static_cast<float>(frame) * 10.0F);
            EXPECT_LE(now, 1U) << frame;
            baked += now;
        }

        EXPECT_GT(baked, 10U);
    }
}

// A view that crosses a map of more rows than the graphics device holds batches lets go of what it left long ago, and shows it again once it comes back.
TEST(TileMapRenderer2DTest, LetsGoOfTheBlocksThatLeftTheViewLongAgo) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    const auto map = std::make_shared<tiled::Map2D>(*fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    map->layers.clear();
    map->width = 512;
    map->height = 512;
    map->addLayer({.name = "wide"});
    map->fill("wide", 0, 0, spatial2d::CellGrid2D(512, 512, 0), {.firstGid = 1});
    TileMapRenderer2D drawing(map);
    // clang-format off
    const auto draw = [&](math::Vec2 center) {
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<Renderer2D>().beginWorld(Camera2D{});
            drawing.draw(engine.getService<Renderer2D>(), {.visible = math::Rect2D::fromCenter(center, {700.0F, 700.0F})}, {.ySort = true});
        }).sprites;
    };
    // clang-format on

    const std::uint64_t before = StaticBatchResource2D::counter.getSnapshot().alive;
    const std::size_t first = draw({400.0F, 400.0F});
    std::uint64_t most = 0;
    for (int place = 0; place < 256; ++place) {
        const int row = place / 16;
        const int column = row % 2 == 0 ? place % 16 : 15 - place % 16;
        EXPECT_GT(draw({(static_cast<float>(column) + 0.5F) * 512.0F, (static_cast<float>(row) + 0.5F) * 512.0F}), 0U);
        most = std::max(most, StaticBatchResource2D::counter.getSnapshot().alive - before);
    }

    // The map holds 8192 rows of a block, and the graphics device 4096 buffers in all.
    EXPECT_LT(most, 1500U);
    EXPECT_EQ(draw({400.0F, 400.0F}), first);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A tile object stands on its bottom edge, so the top of a tall one still shows while its feet lie far below the view, and a turned one shows while any corner may reach it.
TEST(TileMapRenderer2DTest, DrawsTheObjectsThatReachIntoTheView) {
    core::Json document = test::TiledMaps::orthogonalMap();
    // clang-format off
    document["layers"] = core::Json::parse(R"([{"id": 1, "name": "things", "type": "objectgroup", "draworder": "topdown", "objects": [{"id": 1, "name": "tower", "x": 0, "y": 0, "width": 16, "height": 128, "gid": 5}]}])");
    // clang-format on
    std::map<std::string, std::string> files = test::TiledMaps::packageFiles();
    files["content/maps/island.tmj"] = document.dump();
    test::EngineFixture fixture(files);
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    // clang-format off
    const auto drawBelow = [&](float distance) {
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<Renderer2D>().beginWorld(Camera2D{});
            drawing.draw(engine.getService<Renderer2D>(), {.visible = math::Rect2D{0.0F, -200.0F, 100.0F, 200.0F}}, {.offset = {0.0F, distance}});
        }).sprites;
    };
    // clang-format on
    EXPECT_EQ(drawBelow(100.0F), 1U);
    EXPECT_EQ(drawBelow(140.0F), 0U);
}

// An app that zooms far out, or one whose camera lies past the precision of a float, gets an error instead of a frame that never ends.
TEST(TileMapRenderer2DTest, RefusesMoreCopiesOfAnImageThanAViewNeeds) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    std::string error;
    std::size_t far = 0;
    // clang-format off
    far = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginWorld(Camera2D{});
        drawing.drawLayer(renderer, "sky", {.visible = math::Rect2D{4.0e9F, 0.0F, 1024.0F, 48.0F}});
        try {
            drawing.drawLayer(renderer, "sky", {.visible = math::Rect2D{0.0F, 0.0F, 1.0e6F, 48.0F}});
        } catch (const std::invalid_argument& failure) {
            error = failure.what();
        }
    }).sprites;
    // clang-format on
    EXPECT_LE(far, 256U);
    EXPECT_EQ(error, "The image layer \"sky\" would draw more than 65536 copies to fill the view. Give it a larger image or show a smaller part of the map.");
}

// The tiles of an app that runs for days keep the pace of their first minute. The animated tile shows the tree and then the rock, whose image the cell beside it holds too.
TEST(TileMapRenderer2DTest, AnimatesTilesAfterDays) {
    core::Json document = test::TiledMaps::orthogonalMap();
    document["width"] = 2;
    document["height"] = 1;
    // clang-format off
    document["tilesets"][1]["tiles"][0]["animation"] = core::Json::parse(R"([{"tileid": 0, "duration": 100}, {"tileid": 1, "duration": 100}])");
    document["layers"] = core::Json::parse(R"([{"id": 1, "name": "ground", "type": "tilelayer", "width": 2, "height": 1, "data": [100, 101]}])");
    // clang-format on
    std::map<std::string, std::string> files = test::TiledMaps::packageFiles();
    files["content/maps/island.tmj"] = document.dump();
    test::EngineFixture fixture(files);
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    // clang-format off
    const auto textureSwitches = [&] {
        return test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
            engine.getService<Renderer2D>().beginWorld(Camera2D{});
            drawing.draw(engine.getService<Renderer2D>(), {});
        }).textureSwitches;
    };
    // clang-format on
    drawing.update(1.0e6F);
    const std::size_t before = textureSwitches();
    for (int step = 0; step < 6; ++step) {
        drawing.update(1.0F / 60.0F);
    }

    EXPECT_NE(textureSwitches(), before);
    EXPECT_THROW(drawing.update(-1.0F), std::invalid_argument);
    EXPECT_THROW(drawing.update(std::numeric_limits<float>::quiet_NaN()), std::invalid_argument);
}

TEST(TileMapRenderer2DTest, FollowsTheLayersThatJoinAndLeaveItsMap) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    const auto map = std::make_shared<tiled::Map2D>(*fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"));
    TileMapRenderer2D drawing(map, fixture.engine().getService<text::FontLibrary>().getDefaultFamily());
    // clang-format off
    const auto sprites = [&] {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
            drawing.draw(engine.getService<graphics2d::Renderer2D>(), {.center = {32.0F, 24.0F}, .visible = math::Rect2D{0.0F, 0.0F, 64.0F, 48.0F}});
        }));
        fixture.frames(1);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
        return fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites;
    };
    // clang-format on

    EXPECT_EQ(sprites(), 29U);
    map->addLayer({.name = "extra", .kind = tiled::Layer2D::Kind::Tile});
    map->fill("extra", 0, 0, spatial2d::CellGrid2D(2, 1, 0), {.firstGid = 1});
    EXPECT_EQ(sprites(), 31U);
    map->removeLayer("extra");
    EXPECT_EQ(sprites(), 29U);

    // More edits than the map keeps bake every layer again.
    for (std::size_t edit = 0; edit <= tiled::Map2D::kMaxChanges; ++edit) {
        map->setTile("ground", 0, 1, edit == tiled::Map2D::kMaxChanges ? 0U : 1U);
    }

    EXPECT_EQ(sprites(), 28U);
}

TEST(TileMapRenderer2DTest, PlacesMapsAtAWorldOffset) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"), fixture.engine().getService<text::FontLibrary>().getDefaultFamily());
    // clang-format off
    const auto render = [&](const TileMapRenderer2D::View& view, math::Vec2 offset) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
            engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
            drawing.draw(engine.getService<graphics2d::Renderer2D>(), view, {.offset = offset});
        }));
        fixture.frames(1);
        return fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites;
    };
    // clang-format on

    // A map moved by an offset draws the same way when the view moves with it, parallax included, and its tiles leave the view it left.
    const TileMapRenderer2D::View home{.center = {32.0F, 24.0F}, .visible = math::Rect2D{0.0F, 0.0F, 64.0F, 48.0F}};
    const TileMapRenderer2D::View away{.center = {1032.0F, 24.0F}, .visible = math::Rect2D{1000.0F, 0.0F, 64.0F, 48.0F}};
    const std::size_t all = render(home, {});
    EXPECT_EQ(all, 29U);
    EXPECT_EQ(render(away, {1000.0F, 0.0F}), all);
    EXPECT_LT(render(home, {1000.0F, 0.0F}), 16U);
}

TEST(TileMapRenderer2DTest, SortsRowsAndObjectsByTheYTheyStandOn) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"), fixture.engine().getService<text::FontLibrary>().getDefaultFamily());
    const graphics::Texture unit = fixture.engine().getGraphics().createTexture(graphics::Image(4, 4, math::Color::white()));

    // clang-format off
    const auto switches = [&](Renderer2D::SortMode mode, bool ySort, float standing) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&, mode, ySort, standing](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<graphics2d::Renderer2D>();
            renderer.beginWorld(Camera2D{}, {.sort = mode});
            drawing.drawLayer(renderer, "ground", {}, {.ySort = ySort});
            renderer.draw({.texture = unit, .position = {8.0F, standing}, .order = {.depth = standing}});
        }));
        fixture.frames(1);
        return fixture.engine().getService<graphics2d::Renderer2D>().getStats().textureSwitches;
    };
    // clang-format on

    // The ground rows stand on 16, 32 and 48, so a unit between two rows splits the terrain draws, and one below the map comes last.
    EXPECT_EQ(switches(Renderer2D::SortMode::Depth, true, 24.0F), 3U);
    EXPECT_EQ(switches(Renderer2D::SortMode::Depth, true, 100.0F), 2U);
    EXPECT_EQ(switches(Renderer2D::SortMode::Depth, false, 24.0F), 2U);
    EXPECT_EQ(switches(Renderer2D::SortMode::Y, true, 40.0F), 3U);
    EXPECT_EQ(switches(Renderer2D::SortMode::Y, true, 100.0F), 2U);

    // Tile objects and text stand on their bottom edge.
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{}, {.sort = Renderer2D::SortMode::Y});
        drawing.draw(engine.getService<graphics2d::Renderer2D>(), {.center = {32.0F, 24.0F}, .visible = math::Rect2D{0.0F, 0.0F, 64.0F, 48.0F}}, {.ySort = true});
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites, 29U);
}

TEST(TileMapRenderer2DTest, DrawsObliqueMapsWithLayerBlendModes) {
    std::map<std::string, std::string> files = test::TiledMaps::packageFiles();
    files["content/maps/island.tmj"] = test::TiledMaps::obliqueMap().dump();
    test::EngineFixture fixture(files);
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"), fixture.engine().getService<text::FontLibrary>().getDefaultFamily());

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
        drawing.draw(engine.getService<graphics2d::Renderer2D>(), {});
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    // Eleven ground tiles, two decor tiles, one nested tile, three tile objects and two glyphs with their two lines, with the sky hidden.
    EXPECT_EQ(fixture.engine().getService<graphics2d::Renderer2D>().getStats().sprites, 21U);
}

TEST(TileMapRenderer2DTest, DrawsALayerThatMixesWithWhatLiesBelowAsAGroup) {
    std::map<std::string, std::string> files = test::TiledMaps::packageFiles();
    core::Json oblique = test::TiledMaps::obliqueMap();
    for (core::Json& layer : oblique["layers"]) {
        if (layer.value("name", std::string{}) == "decor") {
            layer["mode"] = "overlay";
        }
    }

    files["content/maps/island.tmj"] = oblique.dump();
    test::EngineFixture fixture(files);
    TileMapRenderer2D drawing(fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj"), fixture.engine().getService<text::FontLibrary>().getDefaultFamily());

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});
        drawing.draw(engine.getService<graphics2d::Renderer2D>(), {});
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const Renderer2D::Stats stats = fixture.engine().getService<graphics2d::Renderer2D>().getStats();
    EXPECT_EQ(stats.sprites, 21U);

    // The decor renders into a group, the map draws offscreen up to it, copies what it drew below and goes on, before it reaches the pass of the screen that the composer opens.
    EXPECT_EQ(stats.passes, 4U);
    const core::Json written = tiled::MapWriter2D::write(drawing.getMap(), "maps/island.tmj");
    for (const core::Json& layer : written["layers"]) {
        if (layer.value("name", std::string{}) == "decor") {
            EXPECT_EQ(layer.value("mode", std::string{}), "overlay");
        }
    }
}

TEST(TileMapRenderer2DTest, RejectsDrawingWhatItCannotPlace) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    const auto data = fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj");

    TileMapRenderer2D textless(data);
    std::string error;
    // clang-format off
    fixture.engine().getService<core::SceneManager>().push(std::make_shared<test::DrawingScene>([&](core::Engine& engine) {
        engine.getService<graphics2d::Renderer2D>().beginWorld(Camera2D{});

        try {
            textless.drawLayer(engine.getService<graphics2d::Renderer2D>(), "things", {});
        } catch (const std::logic_error& failure) {
            error = failure.what();
        }

        try {
            textless.drawLayer(engine.getService<graphics2d::Renderer2D>(), "sky", {});
        } catch (const std::invalid_argument& failure) {
            error += failure.what();
        }
    }));
    // clang-format on
    fixture.frames(1);
    EXPECT_NE(error.find("needs a font"), std::string::npos);
    EXPECT_NE(error.find("visible area"), std::string::npos);
}

} // namespace haylen::graphics2d
