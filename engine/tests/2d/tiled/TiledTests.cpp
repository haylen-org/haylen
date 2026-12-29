#include <gtest/gtest.h>

#include <array>
#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>
#include <zlib.h>
#include <zstd.h>

#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/MapQuery2D.hpp"
#include "haylen/2d/tiled/MapWriter2D.hpp"
#include "haylen/2d/tiled/ObjectFactories2D.hpp"
#include "haylen/2d/tiled/PropertyTypes2D.hpp"
#include "haylen/2d/tiled/TiledWorld2D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/Math.hpp"
#include "support/AllocationTracker.hpp"
#include "support/Failure.hpp"
#include "support/TiledHelper.hpp"
#include "support/TiledMaps.hpp"

namespace haylen::tiled {

class MapTest : public ::testing::Test {
  protected:
    // Returns the sentence that refuses the map, or "no error" for one that parses.
    static std::string parseBroken(const haylen::core::Json& document) {
        // clang-format off
        return test::Failure::describe([&document] { static_cast<void>(Map2D::parse(document, "maps/broken.tmj", test::TiledMaps::reader())); });
        // clang-format on
    }

    // A group layer that holds another one until the given count of levels.
    static haylen::core::Json nestGroups(int levels) {
        haylen::core::Json group{{"id", 100}, {"name", "deepest"}, {"type", "group"}};
        for (int level = 1; level < levels; ++level) {
            group = haylen::core::Json{{"id", 100 + level}, {"name", "level"}, {"type", "group"}, {"layers", haylen::core::Json::array({group})}};
        }

        return group;
    }

    // The value of a list property that holds another list until the given count of levels.
    static haylen::core::Json nestLists(int levels) {
        haylen::core::Json items = haylen::core::Json::array();
        for (int level = 1; level < levels; ++level) {
            items = haylen::core::Json::array({haylen::core::Json{{"type", "list"}, {"value", items}}});
        }

        return items;
    }
};

TEST_F(MapTest, ParsesMapsTilesetsLayersAndTemplates) {
    const Map2D map = Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader());

    EXPECT_EQ(map.path, "maps/island.tmj");
    EXPECT_EQ(map.type, "level");
    EXPECT_EQ(map.orientation, Map2D::Orientation::Orthogonal);
    EXPECT_EQ(map.getPixelBounds(), (haylen::math::Rect2D{0.0F, 0.0F, 64.0F, 48.0F}));
    EXPECT_EQ(map.backgroundColor, haylen::math::Color::parse("#FF102030"));
    EXPECT_EQ(map.properties.getString("title", ""), "Island");
    EXPECT_EQ(map.properties.getNumber("level", 0.0), 3.0);
    EXPECT_TRUE(map.properties.getBool("safe", false));
    EXPECT_EQ(test::TiledHelper::property(map.properties, "music").value, "audio/theme.ogg");
    EXPECT_EQ(test::TiledHelper::property(map.properties, "spawn").propertyType, "Spawn");
    EXPECT_EQ(test::TiledHelper::property(map.properties, "spawn").value.at("kind"), "goblin");
    const haylen::core::Json& loot = test::TiledHelper::property(map.properties, "loot").value;
    EXPECT_EQ(test::TiledHelper::property(map.properties, "loot").type, "list");
    EXPECT_EQ(loot[2].at("value"), "audio/coin.ogg");
    EXPECT_EQ(loot[3].at("value")[1].at("value"), "maps/gem.png");
    EXPECT_EQ(loot[4].at("propertytype"), "Spawn");
    EXPECT_FALSE(map.properties.has("missing"));
    EXPECT_EQ(map.properties.getNumber("missing", 4.0), 4.0);

    ASSERT_EQ(map.tilesets.size(), 2U);
    const Tileset2D& terrain = *map.tilesets[0].tileset;
    EXPECT_EQ(terrain.path, "maps/tiles/terrain.tsj");
    EXPECT_EQ(terrain.image, "maps/images/terrain.png");
    EXPECT_EQ(terrain.getSource(5), (haylen::math::Rect2D{16.0F, 16.0F, 16.0F, 16.0F}));
    EXPECT_EQ(test::TiledHelper::tile(terrain, 1).type, "water");
    EXPECT_TRUE(test::TiledHelper::tile(terrain, 1).properties.getBool("deep", false));
    EXPECT_EQ(test::TiledHelper::tile(terrain, 2).animation.size(), 2U);
    EXPECT_FLOAT_EQ(test::TiledHelper::tile(terrain, 2).animation[1].duration, 0.1F);
    EXPECT_EQ(terrain.wangSets.front().tiles.front().wangId[1], 1U);
    EXPECT_EQ(terrain.wangSets.front().type, "shore");
    EXPECT_EQ(terrain.wangSets.front().colors.front().type, "ground");
    EXPECT_FLOAT_EQ(terrain.wangSets.front().colors.front().probability, 0.5F);
    EXPECT_EQ(terrain.properties.getString("theme", ""), "grass");
    EXPECT_EQ(terrain.findTile(7), nullptr);

    const Tileset2D& props = *map.tilesets[1].tileset;
    EXPECT_EQ(test::TiledHelper::tile(props, 0).image, "maps/props/tree.png");
    EXPECT_EQ(props.getSource(0), (haylen::math::Rect2D{0.0F, 0.0F, 16.0F, 32.0F}));
    EXPECT_EQ(test::TiledHelper::tileset(map, 101).firstGid, 100U);
    EXPECT_EQ(test::TiledHelper::tileset(map, 8).firstGid, 1U);
    EXPECT_EQ(map.findTileset(99), nullptr);
    EXPECT_EQ(map.findTileset(102), nullptr);
    EXPECT_EQ(map.findTileset(0), nullptr);

    const Layer2D& ground = test::TiledHelper::layer(map, "ground");
    EXPECT_EQ(ground.getGid(1, 0), 2U);
    EXPECT_EQ(ground.getGid(3, 2), 5U);
    EXPECT_EQ(ground.getGid(9, 9), 0U);
    EXPECT_EQ(test::TiledHelper::layer(map, "decor").getGid(1, 1), 2147483652U);
    EXPECT_EQ(test::TiledHelper::layer(map, "inner").getGid(1, 1), 1U);
    EXPECT_EQ(map.findLayer("missing"), nullptr);
    EXPECT_EQ(test::TiledHelper::layer(map, "group").opacity, 0.5F);

    const Layer2D& things = test::TiledHelper::layer(map, "things");
    ASSERT_EQ(things.objects.size(), 9U);
    EXPECT_EQ(things.objects[0].shape, Object2D::Shape::Point);
    EXPECT_NEAR(things.objects[1].rotation, haylen::math::Math::kPi / 2.0F, 0.0001F);
    EXPECT_EQ(things.objects[2].shape, Object2D::Shape::Ellipse);
    EXPECT_EQ(things.objects[3].points.size(), 3U);
    EXPECT_EQ(things.objects[4].shape, Object2D::Shape::Polyline);
    EXPECT_EQ(things.objects[5].text.horizontalAlign, Object2D::HorizontalAlign::Center);
    EXPECT_EQ(things.objects[5].text.color, haylen::math::Color::fromHex(0xFF00FF00U));
    EXPECT_EQ(things.objects[6].shape, Object2D::Shape::Tile);

    const Object2D& rock = things.objects[7];
    EXPECT_EQ(rock.name, "rock");
    EXPECT_EQ(rock.gid, 5U);
    EXPECT_EQ(rock.templatePath, "maps/templates/rock.tj");
    EXPECT_EQ(rock.position, haylen::math::Vec2(40.0F, 48.0F));
    EXPECT_EQ(things.objects[8].name, "big rock");
    EXPECT_EQ(things.objects[8].properties.getNumber("size", 0.0), 3.0);
    EXPECT_TRUE(things.objects[8].properties.getBool("hard", false));

    const Layer2D& sky = test::TiledHelper::layer(map, "sky");
    EXPECT_EQ(sky.kind, Layer2D::Kind::Image);
    EXPECT_EQ(sky.transparentColor, haylen::math::Color::fromHex(0xFFFF00FFU));
    EXPECT_EQ(sky.parallax, haylen::math::Vec2(0.5F, 0.5F));

    const std::vector<Map2D::Image> images = map.getImages();
    ASSERT_EQ(images.size(), 4U);
    EXPECT_EQ(images.back().path, "maps/backgrounds/sky.png");
}

TEST_F(MapTest, RejectsBrokenData) {
    struct Case {
        std::string_view name{};
        haylen::core::Json document{};
        void (*change)(haylen::core::Json& map) = nullptr;
        std::string_view sentence{};
    };

    // clang-format off
    const haylen::core::Json plain = test::TiledMaps::orthogonalMap();
    const haylen::core::Json endless = test::TiledMaps::infiniteMap();
    const std::vector<Case> cases{
        {"orientation", plain, [](haylen::core::Json& map) { map["orientation"] = "diagonal"; }, R"(The key "orientation" of "maps/broken.tmj" needs "orthogonal", "isometric", "staggered", "hexagonal" or "oblique", not "diagonal".)"},
        {"hexagon side", plain, [](haylen::core::Json& map) { map["hexsidelength"] = -16; }, R"(The Tiled map "maps/broken.tmj" has a negative "hexsidelength".)"},
        {"render order", plain, [](haylen::core::Json& map) { map["renderorder"] = "down"; }, R"(The key "renderorder" of "maps/broken.tmj" needs "right-down", "right-up", "left-down" or "left-up", not "down".)"},
        {"width of another type", plain, [](haylen::core::Json& map) { map["width"] = "wide"; }, R"(The key "width" of "maps/broken.tmj" needs a whole number, not "wide".)"},
        {"negative height", plain, [](haylen::core::Json& map) { map["height"] = -1; }, R"(The Tiled map "maps/broken.tmj" has a negative size.)"},
        {"tile without a width", plain, [](haylen::core::Json& map) { map["tilewidth"] = 0; }, R"(The Tiled map "maps/broken.tmj" needs a positive tile size.)"},
        {"background color", plain, [](haylen::core::Json& map) { map["backgroundcolor"] = "blue"; }, R"(The key "backgroundcolor" of "maps/broken.tmj" needs a color such as "#RRGGBB" or "#AARRGGBB", not "blue".)"},
        {"alignment of objects", plain, [](haylen::core::Json& map) { map["tilesets"][1]["objectalignment"] = "bottomLeft"; }, R"(The key "tilesets[1].objectalignment" of "maps/broken.tmj" needs "unspecified", "topleft", "top", "topright", "left", "center", "right", "bottomleft", "bottom" or "bottomright", not "bottomLeft".)"},
        {"property of another type", plain, [](haylen::core::Json& map) { map["properties"][3]["value"] = "yes"; }, R"(The key "properties[3].value" of "maps/broken.tmj" needs true or false, not "yes".)"},
        {"kind of layer", plain, [](haylen::core::Json& map) { map["layers"][0]["type"] = "shapelayer"; }, R"(The key "layers[0].type" of "maps/broken.tmj" needs "tilelayer", "objectgroup", "imagelayer" or "group", not "shapelayer".)"},
        // Layer caches tell layers apart by their ids.
        {"layer without an id", plain, [](haylen::core::Json& map) { map["layers"][2].erase("id"); }, R"(The file "maps/broken.tmj" lacks the key "layers[2].id".)"},
        {"tileset that a template needs", plain, [](haylen::core::Json& map) { map["tilesets"].erase(0); }, R"(The tile template "maps/templates/rock.tj" uses the tileset "maps/tiles/terrain.tsj", which the Tiled map "maps/broken.tmj" does not list.)"},
        {"negative color of a wang tile", plain, [](haylen::core::Json& map) { map["tilesets"][1]["wangsets"] = haylen::core::Json::parse(R"([{"name": "cliff", "type": "corner", "colors": [{"name": "rock"}], "wangtiles": [{"tileid": 1, "wangid": [0, 1, 0, -1, 0, 1, 0, 1]}]}])"); }, R"(The key "tilesets[1].wangsets[0].wangtiles[0].wangid[3]" of "maps/broken.tmj" needs a whole number from 0 to 255, not -1.)"},
        {"large color of a wang tile", plain, [](haylen::core::Json& map) { map["tilesets"][1]["wangsets"] = haylen::core::Json::parse(R"([{"name": "cliff", "type": "corner", "colors": [{"name": "rock"}], "wangtiles": [{"tileid": 1, "wangid": [0, 1, 0, 300, 0, 1, 0, 1]}]}])"); }, R"(The key "tilesets[1].wangsets[0].wangtiles[0].wangid[3]" of "maps/broken.tmj" needs a whole number from 0 to 255, not 300.)"},
        {"compression", plain, [](haylen::core::Json& map) { map["layers"][0]["compression"] = "lz4"; }, R"(The compression of the tile layer "ground" of the Tiled map "maps/broken.tmj" must be "zlib", "gzip" or "zstd", not "lz4".)"},
        {"data of another compression", plain, [](haylen::core::Json& map) { map["layers"][0]["compression"] = "zstd"; }, R"(The tile data of the layer "ground" of the Tiled map "maps/broken.tmj" could not be decompressed.)"},
        {"data that is no base64", plain, [](haylen::core::Json& map) { map["layers"][0]["data"] = "!!!!"; }, R"(The tile data of the layer "ground" of the Tiled map "maps/broken.tmj" is not valid base64.)"},
        {"data of another size", plain, [](haylen::core::Json& map) { map["layers"][0]["data"] = haylen::core::Json::array({1, 2}); }, R"(The tile data of the layer "ground" of the Tiled map "maps/broken.tmj" does not match the size of the layer.)"},
        {"negative tile", plain, [](haylen::core::Json& map) { map["layers"][6]["layers"][0]["data"][5] = -1; }, R"(The key "layers[6].layers[0].data[5]" of "maps/broken.tmj" needs a whole number from 0 to 4294967295, not -1.)"},
        // Sizes are checked before any cell is read, so a layer whose cell count overflows cannot pass with empty data.
        {"layer of too many cells", plain, [](haylen::core::Json& map) { map["layers"][3].update({{"width", 65536}, {"height", 65536}, {"data", haylen::core::Json::array()}}); }, R"(The tile layer "raw" of the Tiled map "maps/broken.tmj" has more cells than a layer can hold.)"},
        {"layer of a negative size", plain, [](haylen::core::Json& map) { map["layers"][3].update({{"width", -4}, {"height", -3}, {"data", haylen::core::Json::array()}}); }, R"(The tile layer "raw" of the Tiled map "maps/broken.tmj" has a negative size.)"},
        {"chunk of a negative size", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["width"] = -2; }, R"(The tile layer "ground" of the Tiled map "maps/broken.tmj" has a negative size.)"},
        // A chunk whose cells reach far from the origin would overflow the arithmetic over its cells, so it is refused like any hostile file.
        {"chunk at the last cell that a layer reaches", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["x"] = 16777214; }, "no error"},
        {"chunk one cell too far", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["x"] = 16777215; }, R"(The chunk at 16777215, 0 of the tile layer "ground" of the Tiled map "maps/broken.tmj" reaches farther than 16777216 cells from the origin.)"},
        {"chunk at the end of 32 bits", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["x"] = 2147483646; }, R"(The chunk at 2147483646, 0 of the tile layer "ground" of the Tiled map "maps/broken.tmj" reaches farther than 16777216 cells from the origin.)"},
        {"chunk at the end of 64 bits", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["x"] = -9223372036854775807LL; }, R"(The chunk at -9223372036854775807, 0 of the tile layer "ground" of the Tiled map "maps/broken.tmj" reaches farther than 16777216 cells from the origin.)"},
        {"chunk past 64 bits", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["x"] = 18446744073709551615ULL; }, R"(The key "layers[0].chunks[1].x" of "maps/broken.tmj" needs a whole number that fits in 64 bits, not 18446744073709551615.)"},
        {"chunk at a fraction", endless, [](haylen::core::Json& map) { map["layers"][0]["chunks"][1]["x"] = 1e20; }, R"(The key "layers[0].chunks[1].x" of "maps/broken.tmj" needs a whole number, not 1e+20.)"},
        // Group layers and lists of properties nest only so deep, so a hostile file never runs out of stack in the code that walks them.
        {"deepest groups", plain, [](haylen::core::Json& map) { map["layers"].push_back(nestGroups(Map2D::kMaxNesting)); }, "no error"},
        {"groups one level too deep", plain, [](haylen::core::Json& map) { map["layers"].push_back(nestGroups(Map2D::kMaxNesting + 1)); }, R"(The Tiled map "maps/broken.tmj" nests its group layers deeper than 64 levels.)"},
        {"deepest lists", plain, [](haylen::core::Json& map) { map["properties"].push_back({{"name", "nested"}, {"type", "list"}, {"value", nestLists(Map2D::kMaxNesting)}}); }, "no error"},
        {"lists one level too deep", plain, [](haylen::core::Json& map) { map["properties"].push_back({{"name", "nested"}, {"type", "list"}, {"value", nestLists(Map2D::kMaxNesting + 1)}}); }, "The list properties of a Tiled map nest deeper than 64 levels."},
    };
    // clang-format on
    for (const Case& broken : cases) {
        SCOPED_TRACE(broken.name);
        haylen::core::Json map = broken.document;
        broken.change(map);
        EXPECT_EQ(parseBroken(map), broken.sentence);
    }
}

// A layer that claims far more cells than its compressed data holds fails without allocating them, and a map counts the cells of all its layers before it decompresses them.
TEST_F(MapTest, RefusesLayersOfMoreCellsThanTheyHoldWithoutAllocatingThem) {
    for (const std::string compression : {"zlib", "zstd"}) {
        SCOPED_TRACE(compression);
        haylen::core::Json map = test::TiledMaps::orthogonalMap();
        map["layers"][0].update({{"width", 4096}, {"height", 4096}, {"compression", compression}, {"data", test::TiledMaps::encodeTiles({1, 2, 3}, compression)}});
        const test::AllocationTracker allocations;
        const std::string sentence = parseBroken(map);
        EXPECT_EQ(sentence, R"(The tile data of the layer "ground" of the Tiled map "maps/broken.tmj" could not be decompressed.)");
        EXPECT_LT(allocations.getLargest(), std::size_t{1} << 20U);
    }

    // The last layer never gets to say that its data is broken.
    const std::string zeros = test::TiledMaps::encodeTiles(std::vector<std::uint32_t>(static_cast<std::size_t>(Map2D::kMaxCells), 0), "zstd");
    haylen::core::Json map = test::TiledMaps::orthogonalMap();
    for (int index = 0; index < 4; ++index) {
        map["layers"].push_back(haylen::core::Json{{"id", 300 + index}, {"name", "large"}, {"type", "tilelayer"}, {"width", 4096}, {"height", 4096}, {"encoding", "base64"}, {"compression", "zstd"}, {"data", index < 3 ? zeros : "!!!!"}});
    }

    EXPECT_EQ(parseBroken(map), "The tile layers of the Tiled map \"maps/broken.tmj\" hold more than the 67108864 cells that a map holds in all.");
}

TEST_F(MapTest, RefusesCellsTilesAndPropertiesThatItDoesNotHold) {
    Layer2D layer{.width = 2, .height = 2, .gids = std::vector<std::uint32_t>(4, 0)};
    EXPECT_THROW(layer.setGid(2, 0, 1), std::out_of_range);
    Layer2D chunked{.chunks = {{.x = 0, .y = 0, .width = 1, .height = 1, .gids = {0}}}, .infinite = true};
    chunked.setGid(0, 0, 3);
    EXPECT_EQ(chunked.getGid(0, 0), 3U);
    EXPECT_THROW(chunked.setGid(5, 5, 1), std::out_of_range);
    EXPECT_THROW(static_cast<void>(Tileset2D{}.getSource(0)), std::out_of_range);

    const Properties2D titled({{.name = "title", .type = "string", .value = "Island"}});
    try {
        static_cast<void>(titled.getBool("title", false));
        FAIL() << "A text was read as true or false.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), R"(The Tiled property "title" needs true or false, not "Island".)");
    }
}

TEST_F(MapTest, FindsTheTilesOfImageCollectionsPastTheirTileCount) {
    // Tiled keeps the ids of the tiles removed from a collection unused, so the rock keeps the id 3 in a collection of two tiles.
    haylen::core::Json document = test::TiledMaps::orthogonalMap();
    document["tilesets"][1]["tiles"][1]["id"] = 3;
    Map2D map = Map2D::parse(document, "maps/island.tmj", test::TiledMaps::reader());

    EXPECT_EQ(test::TiledHelper::tileset(map, 103).firstGid, 100U);
    EXPECT_EQ(map.findTileset(101), nullptr);
    EXPECT_EQ(map.findTileset(104), nullptr);
    map.setTile("inner", 0, 0, 103);
    EXPECT_EQ(map.getTile("inner", 0, 0), 103U);
    EXPECT_THROW(map.setTile("inner", 0, 0, 101), std::invalid_argument);

    // A tileset that joins leaves the ids of the rock alone.
    auto joined = std::make_shared<Tileset2D>();
    joined->tileSize = {16.0F, 16.0F};
    joined->image = "joined.png";
    joined->tileCount = 4;
    EXPECT_EQ(map.addTileset(joined), 104U);
    EXPECT_EQ(test::TiledHelper::tileset(map, 103).firstGid, 100U);
}

TEST_F(MapTest, ConvertsCellsForEveryOrientation) {
    Map2D map;
    map.width = 10;
    map.height = 10;
    map.tileSize = {64.0F, 32.0F};

    map.orientation = Map2D::Orientation::Orthogonal;
    EXPECT_EQ(map.cellToWorld(2, 3), haylen::math::Vec2(128.0F, 96.0F));
    EXPECT_EQ(map.worldToCell({130.0F, 100.0F}), (std::array<int, 2>{2, 3}));
    EXPECT_EQ(map.objectToWorld({5.0F, 6.0F}), haylen::math::Vec2(5.0F, 6.0F));

    map.orientation = Map2D::Orientation::Isometric;
    EXPECT_EQ(map.cellToWorld(0, 0), haylen::math::Vec2(320.0F, 0.0F));
    EXPECT_EQ(map.cellToWorld(1, 0), haylen::math::Vec2(352.0F, 16.0F));
    EXPECT_EQ(map.worldToCell(map.cellToWorld(3, 4) + haylen::math::Vec2{0.0F, 16.0F}), (std::array<int, 2>{3, 4}));
    EXPECT_EQ(map.objectToWorld({32.0F, 0.0F}), haylen::math::Vec2(352.0F, 16.0F));
    EXPECT_EQ(map.getPixelBounds(), (haylen::math::Rect2D{0.0F, 0.0F, 640.0F, 320.0F}));

    for (const spatial2d::Stagger2D::Axis axis : {spatial2d::Stagger2D::Axis::Y, spatial2d::Stagger2D::Axis::X}) {
        for (const spatial2d::Stagger2D::Index index : {spatial2d::Stagger2D::Index::Odd, spatial2d::Stagger2D::Index::Even}) {
            for (const Map2D::Orientation orientation : {Map2D::Orientation::Staggered, Map2D::Orientation::Hexagonal}) {
                map.orientation = orientation;
                map.staggerAxis = axis;
                map.staggerIndex = index;
                map.hexSideLength = 16;
                for (const auto& [column, row] : std::vector<std::pair<int, int>>{{0, 0}, {3, 4}, {4, 3}, {-1, 2}}) {
                    const haylen::math::Vec2 center = map.cellToWorld(column, row) + map.tileSize * 0.5F;
                    EXPECT_EQ(map.worldToCell(center), (std::array<int, 2>{column, row})) << column << "," << row;
                }

                EXPECT_GT(map.getPixelBounds().width, 0.0F);
            }
        }
    }
}

TEST_F(MapTest, ReadsObliqueMapsBlendModesAndCapsules) {
    Map2D map = Map2D::parse(test::TiledMaps::obliqueMap(), "maps/oblique.tmj", test::TiledMaps::reader());
    EXPECT_EQ(map.orientation, Map2D::Orientation::Oblique);
    EXPECT_EQ(map.orientation, Map2D::Orientation::Oblique);
    EXPECT_EQ(map.skew, haylen::math::Vec2(8.0F, 4.0F));
    EXPECT_EQ(test::TiledHelper::layer(map, "ground").blend, haylen::graphics::BlendMode::Type::Multiply);
    EXPECT_EQ(test::TiledHelper::layer(map, "decor").blend, haylen::graphics::BlendMode::Type::Additive);
    EXPECT_EQ(test::TiledHelper::layer(map, "things").blend, haylen::graphics::BlendMode::Type::Screen);
    EXPECT_EQ(test::TiledHelper::layer(map, "inner").blend, haylen::graphics::BlendMode::Type::Alpha);

    const std::vector<Object2D>& objects = test::TiledHelper::layer(map, "things").objects;
    EXPECT_EQ(objects[6].opacity, 0.25F);
    EXPECT_EQ(objects[0].opacity, 1.0F);
    EXPECT_EQ(objects[9].shape, Object2D::Shape::Capsule);

    // Rows slide right by the horizontal skew and columns slide down by the vertical skew.
    EXPECT_EQ(map.cellToWorld(2, 3), haylen::math::Vec2(56.0F, 56.0F));
    EXPECT_EQ(map.objectToWorld({16.0F, 32.0F}), haylen::math::Vec2(32.0F, 36.0F));
    EXPECT_EQ(map.worldToCell(map.objectToWorld({40.0F, 56.0F})), (std::array<int, 2>{2, 3}));
    EXPECT_EQ(map.worldToCell(map.objectToWorld({-4.0F, 2.0F})), (std::array<int, 2>{-1, 0}));
    EXPECT_EQ(map.getPixelBounds(), (haylen::math::Rect2D{0.0F, 0.0F, 88.0F, 64.0F}));
    map.skew = {-8.0F, 4.0F};
    EXPECT_EQ(map.getPixelBounds(), (haylen::math::Rect2D{-24.0F, 0.0F, 88.0F, 64.0F}));
    EXPECT_EQ(map.worldToCell(map.cellToWorld(3, 1) + haylen::math::Vec2{1.0F, 1.0F}), (std::array<int, 2>{3, 1}));

    haylen::core::Json folded = test::TiledMaps::obliqueMap();
    folded["skewx"] = 16;
    folded["skewy"] = 16;
    EXPECT_THROW(static_cast<void>(Map2D::parse(folded, "maps/folded.tmj", test::TiledMaps::reader())), std::invalid_argument);

    // The modes that mix with what lies below read as they are, and a mode Tiled does not offer stops the map.
    haylen::core::Json blended = test::TiledMaps::orthogonalMap();
    for (const auto& [mode, type] : {std::pair{"overlay", haylen::graphics::BlendMode::Type::Overlay}, std::pair{"color-dodge", haylen::graphics::BlendMode::Type::ColorDodge}, std::pair{"soft-light", haylen::graphics::BlendMode::Type::SoftLight}, std::pair{"exclusion", haylen::graphics::BlendMode::Type::Exclusion}}) {
        blended["layers"][6]["layers"][0]["mode"] = mode;
        EXPECT_EQ(test::TiledHelper::layer(Map2D::parse(blended, "maps/blended.tmj", test::TiledMaps::reader()), "inner").blend, type) << mode;
    }

    blended["layers"][6]["layers"][0]["mode"] = "glow";

    try {
        static_cast<void>(Map2D::parse(blended, "maps/blended.tmj", test::TiledMaps::reader()));
        FAIL() << "The glow blend mode was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The layer \"inner\" of the Tiled map \"maps/blended.tmj\" uses the blend mode \"glow\", which Tiled does not offer. Layers can use \"normal\", \"add\", \"multiply\", \"screen\", \"overlay\", \"darken\", \"lighten\", \"color-dodge\", \"color-burn\", \"hard-light\", \"soft-light\", \"difference\" or \"exclusion\".");
    }

    // Tiled draws the layers of a group with their own modes, so a group mode would silently change nothing.
    haylen::core::Json blendedGroup = test::TiledMaps::orthogonalMap();
    blendedGroup["layers"][6]["mode"] = "add";

    try {
        static_cast<void>(Map2D::parse(blendedGroup, "maps/group.tmj", test::TiledMaps::reader()));
        FAIL() << "The group blend mode was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The group layer \"group\" of the Tiled map \"maps/group.tmj\" uses the blend mode \"add\", which Tiled does not apply to the layers inside it. Set the blend mode on those layers.");
    }

    blendedGroup["layers"][6]["mode"] = "normal";
    EXPECT_EQ(test::TiledHelper::layer(Map2D::parse(blendedGroup, "maps/group.tmj", test::TiledMaps::reader()), "group").blend, haylen::graphics::BlendMode::Type::Alpha);
}

TEST_F(MapTest, ReadsInfiniteMapsAndWorlds) {
    const Map2D infinite = Map2D::parse(test::TiledMaps::infiniteMap(), "maps/infinite.tmj", test::TiledMaps::reader());
    EXPECT_TRUE(infinite.infinite);
    EXPECT_EQ(test::TiledHelper::layer(infinite, "ground").getGid(-1, 1), 4U);
    EXPECT_EQ(test::TiledHelper::layer(infinite, "ground").getGid(1, 0), 6U);
    EXPECT_EQ(test::TiledHelper::layer(infinite, "ground").getGid(5, 5), 0U);

    const std::vector<std::string> files{"maps/world/level_0_0.tmj", "maps/world/level_1_0.tmj", "maps/world/notes.txt", "maps/other/level_9_9.tmj"};
    const TiledWorld2D world = TiledWorld2D::parse(haylen::core::Json::parse(test::TiledMaps::packageFiles().at("content/maps/world/level.world")), "maps/world/level.world", files);
    ASSERT_EQ(world.maps.size(), 3U);
    EXPECT_EQ(world.maps[0].path, "maps/island.tmj");
    EXPECT_EQ(world.maps[0].bounds, (haylen::math::Rect2D{-64.0F, 0.0F, 64.0F, 48.0F}));
    EXPECT_EQ(world.maps[2].path, "maps/world/level_1_0.tmj");
    EXPECT_EQ(world.maps[2].bounds, (haylen::math::Rect2D{64.0F, 0.0F, 64.0F, 48.0F}));

    const haylen::core::Json named = haylen::core::Json::parse(R"({"patterns": [{"regexp": "level_(\\w+)_(\\d+)\\.tmj"}]})");
    try {
        static_cast<void>(TiledWorld2D::parse(named, "maps/world/level.world", {"maps/world/level_east_0.tmj"}));
        FAIL() << "A capture that is not a number was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), R"(The pattern "level_(\w+)_(\d+)\.tmj" of the Tiled world "maps/world/level.world" captures "east", which is not a number.)");
    }

    const haylen::core::Json unclosed = haylen::core::Json::parse(R"({"patterns": [{"regexp": "level_("}]})");
    try {
        static_cast<void>(TiledWorld2D::parse(unclosed, "maps/world/level.world", {}));
        FAIL() << "A pattern that is no regular expression was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), R"(The key "patterns[0].regexp" of "maps/world/level.world" needs a regular expression, not "level_(".)");
    }
}

TEST_F(MapTest, RecordsItsEditsAsChanges) {
    Map2D map = Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader());
    const std::uint32_t ground = test::TiledHelper::layer(map, "ground").id;
    ASSERT_EQ(map.getRevision(), 0U);
    ASSERT_TRUE(map.getChangesSince(0).has_value());
    EXPECT_TRUE(map.getChangesSince(0)->empty());

    // Each edit of cells records the rectangle it changed, and the visibility of a layer records nothing.
    EXPECT_EQ(map.getTile("ground", 0, 1), 3U);
    map.setTile("ground", 0, 1, 1);
    EXPECT_EQ(map.getTile("ground", 0, 1), 1U);
    map.setLayerVisible("ground", false);
    EXPECT_FALSE(test::TiledHelper::layer(map, "ground").visible);
    map.fill("ground", spatial2d::CellGrid2D(2, 2, 0), 1, 1, 1);
    const std::optional<std::span<const Map2D::Change>> edits = map.getChangesSince(0);
    ASSERT_TRUE(edits.has_value());
    ASSERT_EQ(edits->size(), 2U);
    EXPECT_EQ((*edits)[0].revision, 1U);
    EXPECT_EQ((*edits)[0].kind, Map2D::Change::Kind::Cells);
    EXPECT_EQ((*edits)[0].layer, ground);
    EXPECT_EQ((*edits)[1].column, 1);
    EXPECT_EQ((*edits)[1].width, 2);
    EXPECT_EQ(map.getChangesSince(1)->size(), 1U);

    // A fill that fails changes no cell, so what follows the map misses nothing.
    spatial2d::CellGrid2D broken(2, 1, 1);
    broken.set({1, 0}, 5000);
    EXPECT_THROW(map.fill("ground", broken, 1, 1, 1), std::invalid_argument);
    EXPECT_EQ(map.getTile("ground", 1, 1), 1U);

    // A layer that joins records itself, and one that leaves records every layer it groups.
    Layer2D added{.name = "added", .kind = Layer2D::Kind::Tile};
    const std::uint32_t id = map.addLayer(std::move(added)).id;
    EXPECT_EQ(map.getChangesSince(2)->front().kind, Map2D::Change::Kind::Layer);
    EXPECT_EQ(map.getChangesSince(2)->front().layer, id);
    const std::size_t grouped = test::TiledHelper::layer(map, "group").layers.size();
    map.removeLayer("group");
    EXPECT_EQ(map.getChangesSince(3)->size(), grouped + 1);
    EXPECT_EQ(map.getChangesSince(3)->back().kind, Map2D::Change::Kind::Removed);

    // A map keeps a bounded list, so what falls further behind builds everything again.
    for (std::size_t edit = 0; edit < Map2D::kMaxChanges; ++edit) {
        map.setTile("ground", 0, 0, 1);
    }

    EXPECT_FALSE(map.getChangesSince(0).has_value());
    EXPECT_EQ(map.getChangesSince(map.getRevision() - 1)->size(), 1U);
    EXPECT_FALSE(map.getChangesSince(map.getRevision() + 1).has_value());

    // A chunk that takes the place of a larger one records the cells that the larger one held too.
    Map2D endless = Map2D::parse(test::TiledMaps::infiniteMap(), "maps/infinite.tmj", test::TiledMaps::reader());
    endless.setChunk("ground", 32, 32, spatial2d::CellGrid2D(4, 3, 0), 1);
    endless.setChunk("ground", 32, 32, spatial2d::CellGrid2D(2, 2, 0), 1);
    EXPECT_EQ(endless.getChangesSince(1)->front().width, 4);
    EXPECT_EQ(endless.getChangesSince(1)->front().height, 3);

    // A chunk over parts of others takes the cells that it covers from them, and one that it covers whole leaves.
    Map2D streamed = Map2D::parse(test::TiledMaps::infiniteMap(), "maps/infinite.tmj", test::TiledMaps::reader());
    streamed.setChunk("ground", 100, 0, spatial2d::CellGrid2D(4, 4, 0), 1);
    streamed.setChunk("ground", 104, 0, spatial2d::CellGrid2D(4, 4, 0), 1);
    streamed.setChunk("ground", 103, 1, spatial2d::CellGrid2D(1, 1, 0), 1);
    const std::size_t chunks = test::TiledHelper::layer(streamed, "ground").chunks.size();
    streamed.setChunk("ground", 102, 0, spatial2d::CellGrid2D(4, 4, 2), 1);
    EXPECT_EQ(test::TiledHelper::layer(streamed, "ground").chunks.size(), chunks);
    EXPECT_EQ(streamed.getTile("ground", 101, 0), 1U);
    EXPECT_EQ(streamed.getTile("ground", 102, 0), 3U);
    EXPECT_EQ(streamed.getTile("ground", 105, 3), 3U);
    EXPECT_EQ(streamed.getTile("ground", 106, 3), 1U);
    streamed.setTile("ground", 103, 1, 0);
    EXPECT_EQ(streamed.getTile("ground", 103, 1), 0U);
    streamed.removeChunk("ground", 102, 0);
    EXPECT_EQ(streamed.getTile("ground", 103, 0), 0U);
    EXPECT_EQ(streamed.getTile("ground", 107, 0), 1U);
    EXPECT_THROW(map.removeChunk("ground", 0, 0), std::invalid_argument);

    EXPECT_THROW(map.setTile("things", 0, 0, 1), std::invalid_argument);
    EXPECT_THROW(map.setTile("ground", 0, 0, 5000), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(map.getTile("missing", 0, 0)), std::invalid_argument);
    EXPECT_THROW(map.setLayerVisible("missing", true), std::invalid_argument);
}

// Maps of the editor often name a tile layer and an object layer alike, so a call for tiles finds the tiles and a call for objects the objects.
TEST_F(MapTest, FindsALayerByItsNameAndItsKind) {
    Map2D map;
    map.width = 2;
    map.height = 2;
    map.tileSize = {16.0F, 16.0F};
    map.addTileset(std::make_shared<Tileset2D>(Tileset2D{.image = "trees.png", .tileSize = {16.0F, 16.0F}, .columns = 2, .tileCount = 2}));
    map.layers = {{.id = 1, .name = "trees", .kind = Layer2D::Kind::Object, .objects = {{.id = 4, .position = {8.0F, 8.0F}}}}, {.id = 2, .name = "trees", .width = 2, .height = 2, .gids = {0, 0, 0, 0}}};

    map.setTile("trees", 1, 0, 2);
    EXPECT_EQ(map.getTile("trees", 1, 0), 2U);
    int visited = 0;
    map.forEachObject("trees", [&visited](const Object2D& object, haylen::math::Vec2) { visited += object.id == 4 ? 1 : 0; });
    EXPECT_EQ(visited, 1);
    const std::optional<MapQuery2D::TileHit> hit = MapQuery2D(map).raycastTiles("trees", haylen::math::Ray2D::between({0.0F, 8.0F}, {32.0F, 8.0F}));
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(hit->column, 1);
}

// Painting changes the tiles whose colors it changes and no other, so tiles of other sets and chosen variants beside it stay.
TEST_F(MapTest, KeepsTheTilesWhoseTerrainThePaintLeaves) {
    WangSet2D paths{.name = "path", .kind = WangSet2D::Kind::Edge, .colors = {{.name = "stone"}}};
    for (std::uint32_t id = 0; id < 16; ++id) {
        WangSet2D::Tile tile{.tileId = id};
        for (std::uint32_t edge = 0; edge < 4; ++edge) {
            tile.wangId[edge * 2] = static_cast<std::uint8_t>((id >> edge) & 1U);
        }

        paths.tiles.push_back(tile);
    }

    // The tile 21 is a variant of the tile 16, which has stone on every edge, and the tile 41 belongs to no set.
    paths.tiles.push_back({.tileId = 20, .wangId = {1, 0, 1, 0, 1, 0, 1, 0}});
    Map2D map;
    map.width = 3;
    map.height = 3;
    map.tileSize = {16.0F, 16.0F};
    map.addTileset(std::make_shared<Tileset2D>(Tileset2D{.image = "cave.png", .tileSize = {16.0F, 16.0F}, .columns = 8, .tileCount = 64, .tiles = {{20, {.id = 20, .probability = 0.0F}}}, .wangSets = {paths}}));
    map.addLayer({.name = "ground"});
    map.fill("ground", spatial2d::CellGrid2D(3, 3, 40), 1);

    map.paintTerrain("ground", "path", 1, 1, 0);
    EXPECT_EQ(map.getTile("ground", 1, 1), 0U);
    EXPECT_EQ(map.getTile("ground", 1, 0), 41U);
    map.paintTerrain("ground", "path", 1, 1, 1);
    EXPECT_EQ(map.getTile("ground", 1, 1), 16U);
    EXPECT_EQ(map.getTile("ground", 1, 0), 5U);
    EXPECT_EQ(map.getTile("ground", 0, 0), 41U);
    map.setTile("ground", 1, 1, 21);
    map.paintTerrain("ground", "path", 1, 1, 1);
    EXPECT_EQ(map.getTile("ground", 1, 1), 21U);
}

// Tiles with the same colors come out mixed by their probabilities, the same for the same seed, and a turned tile counts with the colors that it shows.
TEST_F(MapTest, PaintsTheVariantsOfATerrainAndReadsTurnedTiles) {
    WangSet2D rock{.name = "rock", .kind = WangSet2D::Kind::Corner, .colors = {{.name = "rock"}}};
    for (std::uint32_t id = 0; id < 16; ++id) {
        WangSet2D::Tile tile{.tileId = id};
        for (std::uint32_t corner = 0; corner < 4; ++corner) {
            tile.wangId[corner * 2 + 1] = static_cast<std::uint8_t>((id >> corner) & 1U);
        }

        rock.tiles.push_back(tile);
    }

    // The tile 16 has rock on every corner as the tile 15 has, and comes three times as often.
    rock.tiles.push_back({.tileId = 16, .wangId = {0, 1, 0, 1, 0, 1, 0, 1}});
    Map2D map;
    map.width = 40;
    map.height = 40;
    map.tileSize = {16.0F, 16.0F};
    map.addTileset(std::make_shared<Tileset2D>(Tileset2D{.image = "cave.png", .tileSize = {16.0F, 16.0F}, .columns = 8, .tileCount = 64, .tiles = {{16, {.id = 16, .probability = 3.0F}}}, .wangSets = {rock}}));
    map.addLayer({.name = "ground"});
    Map2D again = map;
    for (Map2D* painted : {&map, &again}) {
        for (int cell = 0; cell < 1600; ++cell) {
            painted->paintTerrain("ground", "rock", cell % 40, cell / 40, 1, {.seed = 7});
        }
    }

    int common = 0;
    core::Fnv1a<std::uint64_t> tiles;
    for (int cell = 0; cell < 1600; ++cell) {
        const std::uint32_t gid = map.getTile("ground", cell % 40, cell / 40);
        tiles.mix(std::uint64_t{gid});
        ASSERT_TRUE(gid == 16U || gid == 17U) << gid;
        EXPECT_EQ(again.getTile("ground", cell % 40, cell / 40), gid);
        common += gid == 17U ? 1 : 0;
    }
    EXPECT_NEAR(static_cast<float>(common) / 1600.0F, 0.75F, 0.05F);

    // The players of a match paint the same ground on every platform.
    EXPECT_EQ(tiles.getValue(), 0x5b52d2b1e7782ea4ULL);

    // The tile 1 has rock on its top right corner alone. Turned by a quarter it shows it on its bottom right corner, and the paint beside it adds the top right one.
    Map2D turned;
    turned.width = 3;
    turned.height = 3;
    turned.tileSize = {16.0F, 16.0F};
    turned.tilesets = map.tilesets;
    turned.addLayer({.name = "ground"});
    turned.setTile("ground", 0, 1, 2U | Map2D::kFlipDiagonal | Map2D::kFlipHorizontal);
    turned.paintTerrain("ground", "rock", 1, 0, 1);
    EXPECT_EQ(turned.getTile("ground", 0, 1), 4U);
}

// The flags of a hexagonal map turn a tile by 60 and by 120 degrees, and its collision shapes turn with the image.
TEST_F(MapTest, TurnsTheTilesOfHexagonalMaps) {
    Map2D map = Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader());
    map.orientation = Map2D::Orientation::Hexagonal;
    Tileset2D tileset;
    tileset.tileSize = {32.0F, 28.0F};
    tileset.columns = 1;
    tileset.tileCount = 1;
    const Map2D::PlacedTile turned = map.placeTile(tileset, 0, 1U | Map2D::kFlipDiagonal, {0.0F, 28.0F});
    EXPECT_EQ(turned.size, haylen::math::Vec2(32.0F, 28.0F));
    EXPECT_NEAR(haylen::math::Math::degrees(turned.rotation), 60.0F, 1e-3F);
    EXPECT_NEAR(haylen::math::Math::degrees(map.placeTile(tileset, 0, 1U | Map2D::kFlipDiagonal | Map2D::kRotateHexagonal, {}).rotation), 180.0F, 1e-3F);

    // The middle of the top edge moves to the upper right.
    const haylen::math::Vec2 top = turned.toMap({16.0F, 0.0F});
    EXPECT_NEAR(top.x, 16.0F + 14.0F * std::sqrt(0.75F), 1e-3F);
    EXPECT_NEAR(top.y, 14.0F - 7.0F, 1e-3F);
}

TEST_F(MapTest, SpawnsObjectsThroughFactories) {
    haylen::core::Json document = test::TiledMaps::orthogonalMap();
    document["layers"][6]["layers"].push_back(haylen::core::Json::parse(R"({"id": 9, "name": "camp", "type": "objectgroup", "offsetx": 10, "offsety": 20, "objects": [{"id": 20, "type": "player", "x": 1, "y": 2}]})"));
    const Map2D map = Map2D::parse(document, "maps/island.tmj", test::TiledMaps::reader());

    std::vector<std::pair<std::string, haylen::math::Vec2>> spawned;
    ObjectFactories2D factories;
    factories.add("player", [&spawned](const Object2D& object, haylen::math::Vec2 position) { spawned.emplace_back("player " + object.name, position); });
    factories.add("rock", [&spawned](const Object2D& object, haylen::math::Vec2 position) { spawned.emplace_back("rock " + object.name, position); });
    EXPECT_TRUE(factories.has("rock"));
    EXPECT_THROW(factories.add("rock", [](const Object2D&, haylen::math::Vec2) {}), std::invalid_argument);
    EXPECT_THROW(factories.add("", [](const Object2D&, haylen::math::Vec2) {}), std::invalid_argument);

    // The nested layer adds its own offset to the one of its group.
    EXPECT_EQ(factories.spawn(map), 4U);
    ASSERT_EQ(spawned.size(), 4U);
    EXPECT_EQ(spawned[0], std::make_pair(std::string("player spawn"), haylen::math::Vec2(10.0F, 20.0F)));
    EXPECT_EQ(spawned[1], std::make_pair(std::string("rock rock"), haylen::math::Vec2(40.0F, 48.0F)));
    EXPECT_EQ(spawned[2], std::make_pair(std::string("rock big rock"), haylen::math::Vec2(44.0F, 48.0F)));
    EXPECT_EQ(spawned[3], std::make_pair(std::string("player "), haylen::math::Vec2(15.0F, 24.0F)));

    spawned.clear();
    factories.remove("rock");
    EXPECT_FALSE(factories.has("rock"));
    EXPECT_EQ(factories.spawn(map, "camp"), 1U);
    EXPECT_EQ(spawned.front().second, haylen::math::Vec2(15.0F, 24.0F));
    EXPECT_THROW(static_cast<void>(factories.spawn(map, "ground")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(factories.spawn(map, "missing")), std::invalid_argument);

    // A factory may remove itself while it runs, which leaves the later objects of its class alone.
    spawned.clear();
    // clang-format off
    factories.add("rock", [&spawned, &factories](const Object2D& object, haylen::math::Vec2 position) {
        factories.remove("rock");
        spawned.emplace_back("once " + object.name, position);
    });
    // clang-format on
    EXPECT_EQ(factories.spawn(map), 3U);
    ASSERT_EQ(spawned.size(), 3U);
    EXPECT_EQ(spawned[1].first, "once rock");
}

TEST_F(MapTest, WritesMapsThatReadBackUnchanged) {
    const Map2D original = Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader());
    const haylen::core::Json written = MapWriter2D::write(original, "maps/copies/island.tmj");
    EXPECT_EQ(written.at("tilesets")[0].at("image"), "../images/terrain.png");
    EXPECT_FALSE(written.at("tilesets")[0].contains("source"));

    // The copy embeds its tilesets and resolves its templates, so reading it back reads no other file.
    // clang-format off
    const Map2D copy = Map2D::parse(written, "maps/copies/island.tmj", [](const std::string& path) -> haylen::core::Json {
        throw std::runtime_error("The file \"" + path + "\" was read unexpectedly.");
    });
    // clang-format on
    EXPECT_EQ(copy.type, original.type);
    EXPECT_EQ(copy.getPixelBounds(), original.getPixelBounds());
    EXPECT_EQ(copy.backgroundColor, original.backgroundColor);
    EXPECT_EQ(copy.properties.getString("title", ""), "Island");
    EXPECT_EQ(test::TiledHelper::property(copy.properties, "spawn").value.at("kind"), "goblin");
    EXPECT_EQ(test::TiledHelper::property(copy.properties, "loot").value[3].at("value")[1].at("value"), "maps/gem.png");

    ASSERT_EQ(copy.tilesets.size(), original.tilesets.size());

    for (std::size_t index = 0; index < copy.tilesets.size(); ++index) {
        const Tileset2D& from = *original.tilesets[index].tileset;
        const Tileset2D& to = *copy.tilesets[index].tileset;
        EXPECT_EQ(copy.tilesets[index].firstGid, original.tilesets[index].firstGid);
        EXPECT_EQ(to.image, from.image);
        EXPECT_EQ(to.tileCount, from.tileCount);
        EXPECT_EQ(to.wangSets.size(), from.wangSets.size());
    }

    EXPECT_EQ(test::TiledHelper::tile(*copy.tilesets[1].tileset, 0).image, "maps/props/tree.png");
    EXPECT_EQ(test::TiledHelper::tile(*copy.tilesets[0].tileset, 2).animation.size(), 2U);
    EXPECT_EQ(copy.tilesets[0].tileset->wangSets.front().tiles.front().wangId, original.tilesets[0].tileset->wangSets.front().tiles.front().wangId);

    for (const std::string_view name : {"ground", "decor", "inner"}) {
        EXPECT_EQ(test::TiledHelper::layer(copy, name).gids, test::TiledHelper::layer(original, name).gids) << name;
        EXPECT_EQ(test::TiledHelper::layer(copy, name).id, test::TiledHelper::layer(original, name).id) << name;
    }

    EXPECT_EQ(test::TiledHelper::layer(copy, "group").opacity, 0.5F);
    EXPECT_EQ(test::TiledHelper::layer(copy, "sky").image, "maps/backgrounds/sky.png");
    EXPECT_EQ(test::TiledHelper::layer(copy, "sky").parallax, haylen::math::Vec2(0.5F, 0.5F));

    const Layer2D& things = test::TiledHelper::layer(copy, "things");
    const Layer2D& before = test::TiledHelper::layer(original, "things");
    ASSERT_EQ(things.objects.size(), before.objects.size());

    for (std::size_t index = 0; index < things.objects.size(); ++index) {
        EXPECT_EQ(things.objects[index].shape, before.objects[index].shape) << index;
        EXPECT_EQ(things.objects[index].position, before.objects[index].position) << index;
        EXPECT_EQ(things.objects[index].points.size(), before.objects[index].points.size()) << index;
        EXPECT_EQ(things.objects[index].gid, before.objects[index].gid) << index;
    }

    EXPECT_EQ(things.objects[8].name, "big rock");
    EXPECT_TRUE(things.objects[8].properties.getBool("hard", false));

    // The color of an object layer, the grid and the turns of a tileset and the decorations of text read back too.
    EXPECT_EQ(things.color, before.color);
    EXPECT_EQ(copy.tilesets[0].tileset->grid.size, haylen::math::Vec2(32.0F, 16.0F));
    EXPECT_TRUE(copy.tilesets[0].tileset->grid.isometric);
    EXPECT_TRUE(copy.tilesets[0].tileset->transformations.preferUntransformed);
    EXPECT_FALSE(copy.tilesets[0].tileset->transformations.flipVertical);
    EXPECT_EQ(copy.tilesets[1].tileset->grid.size, copy.tilesets[1].tileset->tileSize);
    const auto sign = std::ranges::find(things.objects, std::string("sign"), &Object2D::name);
    ASSERT_NE(sign, things.objects.end());
    EXPECT_TRUE(sign->text.underline && sign->text.strikeout);
    EXPECT_FALSE(sign->text.kerning);

    const Map2D infinite = Map2D::parse(MapWriter2D::write(Map2D::parse(test::TiledMaps::infiniteMap(), "maps/infinite.tmj", test::TiledMaps::reader()), "maps/infinite.tmj"), "maps/infinite.tmj", test::TiledMaps::reader());
    EXPECT_TRUE(infinite.infinite);
    EXPECT_EQ(test::TiledHelper::layer(infinite, "ground").getGid(-1, 1), 4U);
    EXPECT_EQ(test::TiledHelper::layer(infinite, "ground").getGid(1, 0), 6U);

    // The Tiled editor gives a cell to the last chunk that holds it, so every chunk over one cell writes the same tile.
    Map2D streamed = Map2D::parse(test::TiledMaps::infiniteMap(), "maps/infinite.tmj", test::TiledMaps::reader());
    streamed.setChunk("ground", 1, 1, spatial2d::CellGrid2D(2, 2, 2), 1);
    const haylen::core::Json chunks = MapWriter2D::write(streamed, "maps/infinite.tmj")["layers"][0]["chunks"];
    ASSERT_EQ(chunks.size(), 3U);
    EXPECT_EQ(chunks[0]["data"], haylen::core::Json({3, 3, 3, 3}));
    EXPECT_EQ(chunks[2]["data"], haylen::core::Json({5, 6, 7, 3}));
}

// A project fills in the members the map leaves at their defaults, in the properties of its class and in class values, nested classes and the class items of lists alike, and keeps what the map sets.
TEST_F(MapTest, FillsInTheClassMembersOfItsProject) {
    Map2D map = Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader());
    map.applyPropertyTypes(PropertyTypes2D::parse(test::TiledMaps::gameProject(), "maps/game.tiled-project"));
    EXPECT_EQ(map.properties.getNumber("difficulty", 0.0), 1.0);
    EXPECT_EQ(map.properties.getString("title", ""), "Island");
    const haylen::core::Json& spawn = test::TiledHelper::property(map.properties, "spawn").value;
    EXPECT_EQ(spawn.at("count"), 2);
    EXPECT_EQ(spawn.at("kind"), "goblin");
    EXPECT_EQ(spawn.at("reward").at("coins"), 5);
    EXPECT_EQ(spawn.at("reward").at("gem"), false);
    const haylen::core::Json& bat = test::TiledHelper::property(map.properties, "loot").value[4].at("value");
    EXPECT_EQ(bat.at("kind"), "bat");
    EXPECT_EQ(bat.at("count"), 1);

    const PropertyTypes2D types = PropertyTypes2D::parse(test::TiledMaps::gameProject(), "maps/game.tiled-project");
    EXPECT_EQ(types.getClasses().size(), 3U);
    EXPECT_EQ(types.findClass("Kind"), nullptr);
    const PropertyTypes2D looping = PropertyTypes2D::parse(haylen::core::Json::parse(R"({"propertyTypes": [{"name": "Node", "type": "class", "members": [{"name": "next", "type": "class", "propertyType": "Node", "value": {}}]}]})"), "maps/game.tiled-project");
    EXPECT_THROW(static_cast<void>(looping.complete(Properties2D({{.name = "head", .type = "class", .propertyType = "Node", .value = haylen::core::Json::object()}}), "")), std::invalid_argument);

    // A damaged project names its file and the key.
    // clang-format off
    const auto failure = [](std::string_view project) {
        try {
            static_cast<void>(PropertyTypes2D::parse(haylen::core::Json::parse(project), "maps/game.tiled-project"));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string{};
    };
    // clang-format on
    EXPECT_EQ(failure(R"({"propertyTypes": [{"type": "class", "members": []}]})"), R"(The file "maps/game.tiled-project" lacks the key "propertyTypes[0].name".)");
    EXPECT_EQ(failure(R"({"propertyTypes": [{"type": "class", "name": "Spawn", "members": [{"name": ""}]}]})"), R"(The key "propertyTypes[0].members[0].name" of "maps/game.tiled-project" needs a name, not "".)");
}

// A renderer that bakes the cells around a dug tile again visits those cells alone, in the order that the whole layer draws them, whatever the render order and the chunks of the map.
TEST_F(MapTest, VisitsTheCellsOfAnAreaInTheOrderOfTheLayer) {
    using Cell = std::array<int, 2>;
    Layer2D grid{.name = "ground", .kind = Layer2D::Kind::Tile, .width = 40, .height = 30};
    grid.gids.assign(1200, 1);
    grid.gids[5 * 40 + 6] = 0;

    Layer2D endless{.name = "ground", .kind = Layer2D::Kind::Tile, .infinite = true};
    for (const Cell origin : {Cell{0, 0}, Cell{-16, -16}, Cell{16, 0}, Cell{0, -16}}) {
        endless.chunks.push_back({.x = origin[0], .y = origin[1], .width = 16, .height = 16, .gids = std::vector<std::uint32_t>(256, 1)});
    }

    const Map2D::CellArea area{.left = -3, .top = -2, .right = 20, .bottom = 9};
    for (const Map2D::RenderOrder order : {Map2D::RenderOrder::RightDown, Map2D::RenderOrder::RightUp, Map2D::RenderOrder::LeftDown, Map2D::RenderOrder::LeftUp}) {
        Map2D map;
        map.renderOrder = order;
        for (const Layer2D* layer : {&grid, &endless}) {
            std::vector<Cell> expected;
            // clang-format off
            map.forEachCell(*layer, [&](int column, int row, std::uint32_t) {
                if (column >= area.left && column < area.right && row >= area.top && row < area.bottom) {
                    expected.push_back({column, row});
                }
            });
            // clang-format on

            std::vector<Cell> visited;
            map.forEachCell(*layer, area, [&visited](int column, int row, std::uint32_t) { visited.push_back({column, row}); });
            EXPECT_FALSE(visited.empty());
            EXPECT_EQ(visited, expected);
        }
    }
}

} // namespace haylen::tiled
