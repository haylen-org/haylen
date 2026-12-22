#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/tiled/Maps2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::tiled {

// Plugins of every language load Tiled maps by their paths and read and change them by their handles through `haylen.tiled.Maps2D`.
class Maps2DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        maps = fixture.engine().getClient<Maps2DClient>();
        lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    }

    // The names of the objects of a layer, each with its position and its `hp`, joined by commas.
    [[nodiscard]] std::string objectsOf(HaylenHandle map, std::string_view layer) const {
        std::string texts;
        maps.getObjects(map, layer, HaylenSink{.write = &Maps2DServiceTest::collectObject, .user = &texts});
        return texts;
    }

    // The result that a call fails with, or `HAYLEN_RESULT_OK` for a call that worked.
    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    static void collectObject(void* user, const void* item) {
        const Maps2DClient::Object object = Maps2DClient::Object::fromC(*static_cast<const HaylenTiledMaps2DObject*>(item));
        const core::Variant* health = object.properties.find("hp");
        auto& texts = *static_cast<std::string*>(user);
        texts += (texts.empty() ? "" : ",") + std::string(object.name) + " " + std::string(object.type) + " " + std::to_string(static_cast<int>(object.position.x)) + " " + std::to_string(static_cast<int>(object.position.y));
        texts += health == nullptr ? "" : " " + std::to_string(health->getInteger());
    }

    [[nodiscard]] static std::map<std::string, std::string> files() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(32, 16, 0xFFFFFFFFU);
        // clang-format off
        const std::string map = R"({
            "type": "map", "orientation": "orthogonal", "renderorder": "right-down", "width": 3, "height": 2, "tilewidth": 16, "tileheight": 16, "infinite": false,
            "properties": [{"name": "title", "type": "string", "value": "Field"}],
            "tilesets": [{"firstgid": 1, "name": "tiles", "tilewidth": 16, "tileheight": 16, "tilecount": 2, "columns": 2, "image": "tiles.png", "imagewidth": 32, "imageheight": 16}],
            "layers": [
                {"id": 1, "name": "ground", "type": "tilelayer", "width": 3, "height": 2, "data": [1, 2, 1, 0, 0, 2]},
                {"id": 2, "name": "things", "type": "objectgroup", "offsetx": 4, "offsety": 2, "objects": [
                    {"id": 1, "name": "spawn", "type": "player", "x": 8, "y": 4, "width": 0, "height": 0, "properties": [{"name": "hp", "type": "int", "value": 3}]},
                    {"id": 2, "name": "crate", "type": "block", "x": 20, "y": 10, "width": 10, "height": 10}
                ]}
            ]
        })";
        // clang-format on
        return {{"content/maps/field.tmj", map}, {"content/maps/tiles.png", test::TestFiles::toText(image)}};
    }

    test::EngineFixture fixture{files()};
    Maps2DClient maps;
    core::LifetimesClient lifetimes;
};

TEST_F(Maps2DServiceTest, ReadsAndChangesTheCellsObjectsAndPropertiesOfAMap) {
    const HaylenHandle map = maps.load("maps/field.tmj", 0);
    const Maps2DClient::Info info = maps.getInfo(map);
    EXPECT_EQ(info.columns, 3);
    EXPECT_EQ(info.rows, 2);
    EXPECT_EQ(info.tileSize, math::Vec2(16.0F, 16.0F));
    EXPECT_FALSE(info.infinite);

    EXPECT_EQ(maps.getTile(map, "ground", 1, 0), 2U);
    maps.setTile(map, "ground", 0, 1, 2);
    EXPECT_EQ(maps.getTile(map, "ground", 0, 1), 2U);
    EXPECT_GT(maps.getInfo(map).revision, info.revision);
    EXPECT_EQ(resultOf([&] { maps.setTile(map, "ground", 0, 1, 9); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.getTile(map, "things", 0, 0)); }), HAYLEN_RESULT_NOT_FOUND);

    EXPECT_EQ(objectsOf(map, "things"), "spawn player 12 6 3,crate block 24 12");
    EXPECT_EQ(objectsOf(map, ""), "spawn player 12 6 3,crate block 24 12");
    EXPECT_EQ(resultOf([&] { static_cast<void>(objectsOf(map, "ground")); }), HAYLEN_RESULT_NOT_FOUND);

    EXPECT_EQ(maps.getProperty(map, "title").getString(), "Field");
    EXPECT_TRUE(maps.getProperty(map, "music").isNil());
    EXPECT_EQ(maps.cellToWorld(map, 2, 1), math::Vec2(32.0F, 16.0F));
    const Maps2DClient::Cell cell = maps.worldToCell(map, {40.0F, 20.0F});
    EXPECT_EQ(cell.column, 2);
    EXPECT_EQ(cell.row, 1);

    maps.release(map);
    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.getInfo(map)); }), HAYLEN_RESULT_STALE);
}

TEST_F(Maps2DServiceTest, EndsTheHoldOfAMapWithItsOwnerAndRefusesAMissingFile) {
    const HaylenOwner owner = lifetimes.create({});
    const HaylenHandle map = maps.load("maps/field.tmj", owner);
    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.getInfo(map)); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(resultOf([&] { static_cast<void>(maps.load("maps/lake.tmj", 0)); }), HAYLEN_RESULT_NOT_FOUND);
}

} // namespace haylen::tiled
