#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/TileCollision2D.hpp"
#include "haylen/2d/spatial/CellGrid2D.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "support/EngineFixture.hpp"
#include "support/Physics2DHelper.hpp"
#include "support/TiledMaps.hpp"

namespace haylen::physics2d {

class TileCollision2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static bool holdsBody(PhysicsWorld2D& world, math::Vec2 point) {
        std::vector<Body2D> bodies;
        world.queryPoint(point, bodies);
        return !bodies.empty();
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

TEST_F(TileCollision2DTest, BuildsCollisionBodies) {
    test::EngineFixture fixture(test::TiledMaps::packageFiles());
    const auto data = fixture.engine().getAssets().load<std::shared_ptr<tiled::Map2D>>("tiled", "maps/island.tmj");
    PhysicsWorld2D world({.gravity = {}}, backend);
    const TileCollision2D collision(world, data);

    // Each tile layer that collides keeps a body, empty or not, and the object layer adds one more.
    const std::vector<Body2D> bodies = collision.getBodies();
    ASSERT_EQ(bodies.size(), 5U);
    EXPECT_EQ(bodies[1].getChildCount(), 0U);

    // Solid cells that touch merge into one chain loop, which gives two single cells on the first row and a single cell and a pair on the last row.
    const std::vector<Body2D::Outline> outlines = bodies[0].getOutlines();
    ASSERT_EQ(outlines.size(), 4U);

    for (const Body2D::Outline& outline : outlines) {
        EXPECT_TRUE(outline.closed);
        EXPECT_EQ(outline.points.size(), 4U);
        EXPECT_GT(math::Geometry2D::signedArea(outline.points), 0.0F);
    }

    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({24.0F, -10.0F}, {24.0F, 30.0F}))).hit.point.y, 0.0F, 0.01F);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({70.0F, 40.0F}, {30.0F, 40.0F}))).hit.point.x, 64.0F, 0.01F);
    EXPECT_FALSE(world.raycast(math::Ray2D::between({20.0F, 40.0F}, {28.0F, 40.0F})).has_value());

    // The zone is a sensor child of the compound of its layer.
    std::vector<Body2D> zone;
    world.queryPoint({-4.0F, 4.0F}, zone, {.sensors = true});
    ASSERT_EQ(zone.size(), 1U);
    EXPECT_FALSE(zone.front().isSensor());
    const std::shared_ptr<const CollisionShape2D> parts = zone.front().getShape();
    ASSERT_TRUE(parts);
    const std::vector<CollisionShape2D::Child>& children = std::get<CollisionShape2D::Compound>(parts->getGeometry()).children;
    EXPECT_TRUE(std::ranges::any_of(children, [](const CollisionShape2D::Child& child) { return child.sensor.value_or(false); }));
    EXPECT_GE(bodies[3].getChildCount(), 5U);
}

TEST_F(TileCollision2DTest, TracesTileCollisionAgainAfterSetTile) {
    // A tileset of a slope and a one-way ledge joins the terrain tiles.
    core::Json document = test::TiledMaps::orthogonalMap();
    // clang-format off
    document["tilesets"].push_back(core::Json::parse(R"({"firstgid": 200, "name": "shapes", "tilewidth": 16, "tileheight": 16, "tilecount": 2, "columns": 0, "tiles": [
        {"id": 0, "image": "props/rock.png", "imagewidth": 16, "imageheight": 16, "objectgroup": {"objects": [{"id": 1, "x": 0, "y": 0, "polygon": [{"x": 0, "y": 16}, {"x": 16, "y": 0}, {"x": 16, "y": 16}]}]}},
        {"id": 1, "image": "props/rock.png", "imagewidth": 16, "imageheight": 16, "objectgroup": {"objects": [{"id": 1, "x": 0, "y": 0, "width": 16, "height": 4, "properties": [{"name": "oneWay", "type": "bool", "value": true}]}]}}
    ]})"));
    // clang-format on
    const auto map = std::make_shared<tiled::Map2D>(tiled::Map2D::parse(document, "maps/island.tmj", test::TiledMaps::reader()));
    PhysicsWorld2D world({.gravity = {}}, backend);
    TileCollision2D collision(world, map);
    const Body2D ground = collision.getBodies().front();
    ASSERT_EQ(ground.getOutlines().size(), 4U);

    // Filling the gap of the last row joins its cells into one loop once the world steps, and clearing a cell of the first row takes its loop away.
    map->setTile("ground", 1, 2, 5);
    EXPECT_EQ(ground.getOutlines().size(), 4U);
    world.step(1.0F / 60.0F);
    EXPECT_EQ(ground.getOutlines().size(), 3U);
    map->setTile("ground", 1, 0, 0);
    collision.update();
    EXPECT_EQ(ground.getOutlines().size(), 2U);
    EXPECT_FALSE(world.raycast(math::Ray2D::between({24.0F, -10.0F}, {24.0F, 15.0F})).has_value());

    // A slope that stands on the last row merges into its loop, and a one-way ledge stays a child of its own.
    map->setTile("ground", 1, 1, 200);
    collision.update();
    EXPECT_EQ(ground.getOutlines().size(), 2U);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({31.0F, 2.0F}, {31.0F, 40.0F}))).hit.point.y, 17.0F, 0.01F);
    map->setTile("ground", 0, 0, 201);
    collision.update();
    std::vector<Body2D> ledge;
    world.queryPoint({8.0F, 2.0F}, ledge);
    ASSERT_EQ(ledge.size(), 1U);
    EXPECT_EQ(ledge.front(), ground);
    const std::shared_ptr<const CollisionShape2D> parts = ground.getShape();
    ASSERT_TRUE(parts);
    const std::vector<CollisionShape2D::Child>& children = std::get<CollisionShape2D::Compound>(parts->getGeometry()).children;
    EXPECT_EQ(std::ranges::count_if(children, [](const CollisionShape2D::Child& child) { return child.material && child.material->oneWay == math::Vec2{0.0F, -1.0F}; }), 1);

    // Once its world is destroyed the collision has nothing left to follow, and the map still changes its tiles.
    PhysicsWorld2D gone{{}, backend};
    TileCollision2D lost(gone, map);
    gone.destroy();
    map->setTile("ground", 0, 0, 0);
    lost.update();
    lost.remove();
    EXPECT_EQ(map->getTile("ground", 0, 0), 0U);
}

TEST_F(TileCollision2DTest, FollowsTheLayersThatJoinAndLeaveItsMap) {
    const auto map = std::make_shared<tiled::Map2D>(tiled::Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader()));
    PhysicsWorld2D world({.gravity = {}}, backend);
    TileCollision2D collision(world, map);
    ASSERT_EQ(collision.getBodies().size(), 5U);

    // A tile layer that joins gets a body after the bodies of the layers under it, and a group that leaves takes the bodies of its layers along.
    map->addLayer({.name = "extra", .kind = tiled::Layer2D::Kind::Tile});
    map->fill("extra", 3, 0, spatial2d::CellGrid2D(1, 1, 1), {.firstGid = 1});
    collision.update();
    const std::vector<Body2D> joined = collision.getBodies();
    ASSERT_EQ(joined.size(), 6U);
    EXPECT_EQ(joined.back().getOutlines().size(), 1U);
    map->removeLayer("group");
    collision.update();
    ASSERT_EQ(collision.getBodies().size(), 5U);
    EXPECT_EQ(collision.getBodies().back(), joined.back());

    // More edits than the map keeps build every body again, and removing the collision removes its bodies.
    for (std::size_t edit = 0; edit <= tiled::Map2D::kMaxChanges; ++edit) {
        map->setTile("extra", 3, 0, 0);
    }

    collision.update();
    const std::vector<Body2D> rebuilt = collision.getBodies();
    ASSERT_EQ(rebuilt.size(), 5U);
    EXPECT_TRUE(rebuilt.back().getOutlines().empty());
    collision.remove();
    EXPECT_FALSE(collision.isValid());
    EXPECT_FALSE(rebuilt.front().isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
}

TEST_F(TileCollision2DTest, LeavesALayerWhoseBodyTheAppDestroyedWithoutCollision) {
    const auto map = std::make_shared<tiled::Map2D>(tiled::Map2D::parse(test::TiledMaps::orthogonalMap(), "maps/island.tmj", test::TiledMaps::reader()));
    PhysicsWorld2D world({.gravity = {}}, backend);
    TileCollision2D collision(world, map);
    const math::Ray2D down = math::Ray2D::between({24.0F, -10.0F}, {24.0F, 15.0F});
    ASSERT_TRUE(world.raycast(down).has_value());
    Body2D ground = collision.getBodies().front();
    ground.remove();
    ASSERT_EQ(collision.getBodies().size(), 4U);

    // Neither the edit of a cell nor more edits than the map keeps bring it back, and the other layers go on following the map.
    map->setTile("ground", 1, 2, 5);
    world.step(1.0F / 60.0F);
    for (std::size_t edit = 0; edit <= tiled::Map2D::kMaxChanges; ++edit) {
        map->setTile("ground", 1, 0, 5);
    }

    world.step(1.0F / 60.0F);
    EXPECT_FALSE(world.raycast(down).has_value());
    EXPECT_EQ(collision.getBodies().size(), 4U);
    EXPECT_EQ(world.getStats().bodies, 4);
}

TEST_F(TileCollision2DTest, BuildsObliqueAndCapsuleCollision) {
    const auto map = std::make_shared<tiled::Map2D>(tiled::Map2D::parse(test::TiledMaps::obliqueMap(), "maps/oblique.tmj", test::TiledMaps::reader()));
    PhysicsWorld2D world({.gravity = {}}, backend);
    const TileCollision2D collision(world, map);
    ASSERT_EQ(collision.getBodies().size(), 5U);

    // The solid tile in the second column of the first row hangs from the skewed corner of the cell below it.
    EXPECT_TRUE(world.raycast(math::Ray2D::between({26.0F, -20.0F}, {26.0F, 18.0F})).has_value());
    EXPECT_FALSE(world.raycast(math::Ray2D::between({18.0F, -20.0F}, {18.0F, 2.0F})).has_value());

    // The capsule keeps its round caps under the shear.
    EXPECT_TRUE(holdsBody(world, map->objectToWorld({120.0F, 5.0F})));
    EXPECT_TRUE(holdsBody(world, map->objectToWorld({101.0F, 5.0F})));
    EXPECT_FALSE(holdsBody(world, map->objectToWorld({100.5F, 0.5F})));

    core::Json upright = test::TiledMaps::orthogonalMap();
    upright["layers"][4]["objects"] = core::Json::parse(R"([{"id": 1, "type": "collision", "x": 100, "y": 0, "width": 10, "height": 40, "capsule": true}, {"id": 2, "type": "collision", "x": 200, "y": 0, "width": 12, "height": 12, "capsule": true}])");
    PhysicsWorld2D other({.gravity = {}}, backend);
    const TileCollision2D straight(other, std::make_shared<tiled::Map2D>(tiled::Map2D::parse(upright, "maps/upright.tmj", test::TiledMaps::reader())));
    EXPECT_TRUE(holdsBody(other, {105.0F, 1.0F}));
    EXPECT_TRUE(holdsBody(other, {105.0F, 39.0F}));
    EXPECT_FALSE(holdsBody(other, {100.5F, 0.5F}));
    EXPECT_TRUE(holdsBody(other, {206.0F, 6.0F}));
    EXPECT_FALSE(holdsBody(other, {200.5F, 0.5F}));
}

TEST_F(TileCollision2DTest, PlacesTileObjectCollisionLikeTheirImagesAndReadsLayerFilters) {
    // The tree tileset aligns its objects by their bottom center, so the tree at 16, 48 covers 8 to 24 across and 16 to 48 down.
    core::Json document = test::TiledMaps::orthogonalMap();
    document["layers"][4]["objects"] = core::Json::parse(R"([{"id": 1, "type": "collision", "x": 16, "y": 48, "width": 16, "height": 32, "gid": 100}])");
    document["layers"][4]["properties"] = core::Json::parse(R"([{"name": "category", "type": "int", "value": 4}, {"name": "mask", "type": "int", "value": 6}])");
    PhysicsWorld2D world({.gravity = {}}, backend);
    const TileCollision2D collision(world, std::make_shared<tiled::Map2D>(tiled::Map2D::parse(document, "maps/island.tmj", test::TiledMaps::reader())));
    const std::vector<Body2D> bodies = collision.getBodies();
    ASSERT_EQ(bodies.size(), 5U);

    const PhysicsQueryFilter2D probe{.mask = 4};
    std::vector<Body2D> tree;
    world.queryPoint({10.0F, 24.0F}, tree, probe);
    ASSERT_EQ(tree.size(), 1U);
    EXPECT_EQ(tree.front().getFilter().category, 4U);
    EXPECT_EQ(tree.front().getFilter().mask, 6U);
    world.queryPoint({28.0F, 24.0F}, tree, probe);
    EXPECT_TRUE(tree.empty());
    EXPECT_EQ(bodies[0].getFilter().category, 1U);

    // Collision bits are whole numbers of 32 bits, which a negative mask is not.
    document["layers"][4]["properties"][1]["value"] = -1;
    const auto negative = std::make_shared<tiled::Map2D>(tiled::Map2D::parse(document, "maps/island.tmj", test::TiledMaps::reader()));
    PhysicsWorld2D other({.gravity = {}}, backend);
    try {
        const TileCollision2D refused(other, negative);
        FAIL() << "The negative mask was accepted.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The collision property \"mask\" of the Tiled layer \"things\" needs a whole number of 32 bits, from 0 to 4294967295.");
    }

    // The bodies of the layers before the one that refused its collision leave the world with it.
    EXPECT_EQ(other.getStats().bodies, 0);
}

TEST_F(TileCollision2DTest, ScalesTheOffsetsAndCollisionShapesOfGridSizedTiles) {
    // Tiles painted at 32 pixels draw on a grid of 16, so their offset of 8 pixels moves them by 4 and their collision shapes shrink with them, as Tiled draws them.
    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "type": "map", "orientation": "orthogonal", "renderorder": "right-down", "width": 3, "height": 2, "tilewidth": 16, "tileheight": 16, "infinite": false,
        "tilesets": [{"firstgid": 1, "name": "painted", "tilewidth": 32, "tileheight": 32, "tilecount": 2, "columns": 2, "image": "images/painted.png", "imagewidth": 64, "imageheight": 32,
            "tilerendersize": "grid", "tileoffset": {"x": 8, "y": 0}, "tiles": [
                {"id": 0, "objectgroup": {"objects": [{"id": 1, "x": 0, "y": 0, "width": 32, "height": 32}]}},
                {"id": 1, "objectgroup": {"objects": [{"id": 1, "x": 0, "y": 16, "width": 32, "height": 16}]}}
            ]}],
        "layers": [{"id": 1, "name": "ground", "type": "tilelayer", "width": 3, "height": 2, "data": [1, 1, 0, 0, 0, 2]}]
    })");
    // clang-format on
    PhysicsWorld2D world({.gravity = {}}, backend);
    const TileCollision2D collision(world, std::make_shared<tiled::Map2D>(tiled::Map2D::parse(document, "maps/painted.tmj", test::TiledMaps::reader())));
    const Body2D ground = collision.getBodies().front();

    // The two full tiles of the first row fill their cells and merge into one loop, and the half tile covers the lower half of its cell.
    EXPECT_EQ(ground.getOutlines().size(), 2U);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({-10.0F, 8.0F}, {50.0F, 8.0F}))).hit.point.x, 4.0F, 0.01F);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({50.0F, 8.0F}, {-10.0F, 8.0F}))).hit.point.x, 36.0F, 0.01F);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({44.0F, 17.0F}, {44.0F, 40.0F}))).hit.point.y, 24.0F, 0.01F);
    EXPECT_NEAR(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({60.0F, 28.0F}, {30.0F, 28.0F}))).hit.point.x, 52.0F, 0.01F);
}

} // namespace haylen::physics2d
