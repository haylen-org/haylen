#include <gtest/gtest.h>

#include <cstddef>
#include <functional>
#include <map>
#include <string>

#include "LevelPlugin.h"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/TileMaps2DClient.hpp"
#include "haylen/2d/tiled/Maps2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Names.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics2d {

// Plugins of every language draw the Tiled maps of the app through `haylen.graphics2d.TileMaps2D`, such as a plugin of C that shows a level with its water in every frame.
class TileMaps2DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        // clang-format off
        getRenderer().addCanvasOverlay([this](Renderer2D& renderer) {
            renderer.visitDrawn([this](const Renderer2D::Drawn& drawn) {
                if (!drawn.label.empty()) {
                    picture = drawn.label;
                }
            });
        }, lifetime.getLifetime());
        // clang-format on
        ASSERT_EQ(getLevels().open(levels.self, "maps/shore.tmj", &failure), HAYLEN_RESULT_OK) << message;
    }

    [[nodiscard]] Renderer2D& getRenderer() {
        return app.engine().getService<Renderer2D>();
    }
    [[nodiscard]] const TestLevelsTable& getLevels() const {
        return *static_cast<const TestLevelsTable*>(levels.table);
    }

    // Plays a sixtieth of a second and returns how many tiles the plugin drew.
    [[nodiscard]] std::size_t countTiles() {
        app.frames(1, 1.0 / 60.0);
        EXPECT_EQ(app.engine().getError(), nullptr);
        return getRenderer().getStats().sprites;
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    // A shore of three tiles of sand over one of water, whose two pictures change every tenth of a second.
    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::string image = test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFFFFFFU));
        // clang-format off
        const std::string map = R"({
            "type": "map", "orientation": "orthogonal", "renderorder": "right-down", "width": 3, "height": 2, "tilewidth": 16, "tileheight": 16, "infinite": false,
            "tilesets": [{"firstgid": 1, "name": "shore", "tilewidth": 16, "tileheight": 16, "tilecount": 3, "columns": 0, "tiles": [
                {"id": 0, "image": "sand.png", "imagewidth": 16, "imageheight": 16},
                {"id": 1, "image": "low.png", "imagewidth": 16, "imageheight": 16, "animation": [{"tileid": 1, "duration": 100}, {"tileid": 2, "duration": 100}]},
                {"id": 2, "image": "high.png", "imagewidth": 16, "imageheight": 16}
            ]}],
            "layers": [
                {"id": 1, "name": "ground", "type": "tilelayer", "width": 3, "height": 2, "data": [1, 1, 1, 0, 0, 0]},
                {"id": 2, "name": "water", "type": "tilelayer", "width": 3, "height": 2, "data": [0, 0, 0, 2, 0, 0]}
            ]
        })";
        // clang-format on
        return {{"content/maps/shore.tmj", map}, {"content/maps/sand.png", image}, {"content/maps/low.png", image}, {"content/maps/high.png", image}};
    }

    test::EngineFixture app{files(), nullptr, {.appPlugins = {{.id = "c-levels", .entry = &haylen_plugin_c_levels}}}};
    HaylenObject levels = app.engine().findObject(core::Names::intern(TEST_LEVELS_SERVICE));
    std::string picture;
    core::LifetimeSource lifetime;
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

TEST_F(TileMaps2DServiceTest, APluginDrawsAMapWholeOrByLayerWithItsAnimatedTiles) {
    EXPECT_EQ(countTiles(), 4U);
    EXPECT_EQ(picture, "maps/low.png");
    app.frames(7, 1.0 / 60.0);
    EXPECT_EQ(picture, "maps/high.png");

    getLevels().show(levels.self, "ground");
    EXPECT_EQ(countTiles(), 3U);
    getLevels().show(levels.self, "water");
    EXPECT_EQ(countTiles(), 1U);

    // A cell that another part of the app changes draws from the next frame.
    getLevels().show(levels.self, "");
    const auto maps = app.engine().getClient<tiled::Maps2DClient>();
    const HaylenHandle map = maps.load("maps/shore.tmj", 0);
    maps.setTile(map, "ground", 2, 1, 1);
    EXPECT_EQ(countTiles(), 5U);
    maps.release(map);

    // Nothing draws where the camera shows no part of the map.
    getLevels().look(levels.self, 5000.0F, 5000.0F);
    EXPECT_EQ(countTiles(), 0U);
}

TEST_F(TileMaps2DServiceTest, FailsForWhatItCannotDraw) {
    const auto maps = app.engine().getClient<tiled::Maps2DClient>();
    const auto drawings = app.engine().getClient<TileMaps2DClient>();
    const HaylenHandle map = maps.load("maps/shore.tmj", 0);
    const HaylenHandle drawing = drawings.create(0, {.map = map});
    maps.release(map);
    EXPECT_EQ(resultOf([&] { static_cast<void>(drawings.create(0, {.map = map})); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { drawings.draw(drawing, {.mapLayer = "sky"}); }), HAYLEN_RESULT_NOT_FOUND);
    EXPECT_EQ(resultOf([&] { drawings.draw(drawing, {}); }), HAYLEN_RESULT_INVALID) << "No canvas is open.";
    EXPECT_EQ(resultOf([&] { drawings.update(drawing, -0.1F); }), HAYLEN_RESULT_INVALID);
    drawings.release(drawing);
    EXPECT_EQ(resultOf([&] { drawings.update(drawing, 0.1F); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::graphics2d
