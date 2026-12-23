#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/3d/spatial/Cell.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/TileOrientation3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"
#include "support/TestFiles.hpp"

namespace haylen::terrain3d {

// Draws and collides with the maps of `tileMap3d` components in the worlds of their tree.
class TileMapComponent3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    // An empty map with cells of one meter on a side: the tile 0 is a slab a quarter of a meter high, the tile 1 a full block of ice and the tile 2 a bush that nothing collides with.
    [[nodiscard]] static std::shared_ptr<TileMap3D> makeMap(test::EngineFixture& app) {
        auto tileset = std::make_shared<Tileset3D>();
        static_cast<void>(tileset->addTile(makeBox(app, "slab", 0.25F, Tileset3D::Collider::Box, 0.8F)));
        static_cast<void>(tileset->addTile(makeBox(app, "ice", 1.0F, Tileset3D::Collider::Mesh, 0.0F)));
        static_cast<void>(tileset->addTile(makeBox(app, "bush", 1.0F, Tileset3D::Collider::None, 0.2F)));
        return std::make_shared<TileMap3D>(std::move(tileset));
    }

    // A box as wide as a cell that stands on its floor.
    [[nodiscard]] static Tileset3D::Tile makeBox(test::EngineFixture& app, const std::string& name, float height, Tileset3D::Collider collider, float friction) {
        const graphics3d::Mesh3D mesh = graphics3d::Mesh3D::create(app.engine().getGraphics(), graphics3d::Primitives3D::box({.size = {1.0F, height, 1.0F}}), {.keepData = true});
        return {.name = name, .mesh = mesh, .materials = {graphics3d::Material3D::create()}, .transform = math::Mat4::compose({0.0F, height * 0.5F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .collider = collider, .friction = friction};
    }

    [[nodiscard]] Terrain3DPlugin& plugin() {
        return app.engine().getService<Terrain3DPlugin>();
    }

    [[nodiscard]] nodes::Component add(math::Vec3 position, const core::Json& options = core::Json::object()) {
        return tree->add({.position = position}).addComponent(plugin().getTileMapType(), options);
    }

    // Plays a frame and shows the render world to a view.
    void look() {
        app.frames(1, kStep);
        world->seeParts({.world = world, .camera = camera, .viewer = {}});
        world->prepareParts();
    }

    // How many copies each instance of the world draws, in the order of the instances.
    [[nodiscard]] std::vector<std::size_t> getCopies() const {
        std::vector<std::size_t> counts;
        for (const graphics3d::RenderWorld3D::Batch& batch : world->getInstances().batches) {
            counts.push_back(batch.copies.transforms.size());
        }

        std::ranges::sort(counts);
        return counts;
    }

    // The height that a ray straight down meets in the physics world.
    [[nodiscard]] std::optional<float> dropRay(float x, float z) const {
        const std::optional<physics3d::RaycastHit3D> hit = physics->raycast(math::Ray3D{{x, 100.0F, z}, {0.0F, -1.0F, 0.0F}});
        return hit ? std::optional<float>(hit->hit.point.y) : std::nullopt;
    }

    // A model with the triangle of the test files as the nodes `flag`, which lies far to the side and twice as large, and `sign`.
    [[nodiscard]] static std::string makeModel() {
        test::GltfFiles::File file = test::GltfFiles::triangle();
        file.document["nodes"] = core::Json::parse(R"([{"name": "flag", "mesh": 0, "translation": [50, 0, 0], "scale": [2, 2, 2]}, {"name": "sign", "mesh": 0}])");
        file.document["scenes"][0]["nodes"] = {0, 1};
        const std::vector<std::uint8_t> bytes = test::GltfFiles::glb(file);
        return {bytes.begin(), bytes.end()};
    }

    // clang-format off
    test::EngineFixture app{{
        {"content/levels/kit.glb", makeModel()},
        {"content/levels/kit.tileset3d", R"({"model": "kit.glb", "collider": "mesh", "tiles": [{"name": "sign"}, {"name": "banner", "node": "flag", "position": [0, 1, 0], "collider": "none"}]})"},
        {"content/levels/hall.tilemap3d", R"({"tileset": "kit.tileset3d", "cellSize": [2, 2, 2], "tiles": ["banner", "sign"], "runs": [0, 0, 0, 3, 1, 4, 0, 1, 0, 1, 0, 4]})"},
    }};
    // clang-format on
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<graphics3d::RenderWorld3D> world = app.engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*nodesWorld);
    std::shared_ptr<physics3d::World> physics = app.engine().getService<physics3d::Physics3DPlugin>().getWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    graphics3d::Camera3D camera;
};

// Every tile of a chunk draws as one instance with a copy for each cell, an edit makes only the batches that it changes again, and the map follows its node and leaves with it.
TEST_F(TileMapComponent3DTest, DrawsTheCopiesOfATileInAChunkAtOnce) {
    const std::shared_ptr<TileMap3D> map = makeMap(app);
    map->fill({0, 0, 0}, {19, 0, 3}, {.tile = 0});
    map->setTile({5, 1, 1}, {.tile = 2});
    const nodes::Component component = add({100.0F, 0.0F, 0.0F});
    plugin().setTileMap(component, map);
    look();
    EXPECT_EQ(getCopies(), (std::vector<std::size_t>{1, 16, 64}));
    EXPECT_EQ(world->getInstances().transforms[0].getTranslation(), (math::Vec3{100.0F, 0.0F, 0.0F}));

    // clang-format off
    const auto findSlot = [this](std::size_t copies) {
        const graphics3d::RenderWorld3D::Instances instances = world->getInstances();
        const auto found = std::ranges::find(instances.batches, copies, [](const graphics3d::RenderWorld3D::Batch& batch) { return batch.copies.transforms.size(); });
        return found == instances.batches.end() ? std::nullopt : std::optional(instances.slots[static_cast<std::size_t>(found - instances.batches.begin())]);
    };
    // clang-format on
    const std::optional<std::uint32_t> kept = findSlot(16);
    map->setTile({5, 1, 1}, {});
    map->setTile({5, 0, 1}, {});
    look();
    EXPECT_EQ(getCopies(), (std::vector<std::size_t>{16, 63}));
    EXPECT_EQ(findSlot(16), kept);

    nodes3d::Node3D node = nodes3d::Node3D::from(component.getNode());
    node.setPosition({0.0F, 5.0F, 0.0F});
    look();
    EXPECT_EQ(world->getInstances().transforms[0].getTranslation(), (math::Vec3{0.0F, 5.0F, 0.0F}));
    EXPECT_EQ(map->getCell({0.5F, 5.5F, 0.5F}), (spatial3d::Cell{0, 0, 0}));

    node.destroy();
    look();
    EXPECT_EQ(world->size(), 0U);
}

// The tiles collide by their own shapes and materials, turned with their cells, and a tile without a collider makes no body.
TEST_F(TileMapComponent3DTest, CollidesWithTheShapesAndMaterialsOfItsTiles) {
    const std::shared_ptr<TileMap3D> map = makeMap(app);
    map->setTile({0, 0, 0}, {.tile = 0});
    map->setTile({1, 0, 0}, {.tile = 0, .orientation = {TileOrientation3D::Direction::Down, 0}});
    map->setTile({2, 0, 0}, {.tile = 2});
    const nodes::Component component = add({10.0F, 0.0F, 0.0F});
    plugin().setTileMap(component, map);
    app.frames(1, kStep);
    EXPECT_EQ(plugin().getBodies(component).size(), 1U);
    EXPECT_NEAR(dropRay(10.5F, 0.5F).value_or(-1.0F), 0.25F, 0.01F);
    EXPECT_NEAR(dropRay(11.5F, 0.5F).value_or(-1.0F), 1.0F, 0.01F);
    EXPECT_FALSE(dropRay(12.5F, 0.5F).has_value());

    map->setTile({2, 0, 0}, {.tile = 1});
    app.frames(1, kStep);
    ASSERT_EQ(plugin().getBodies(component).size(), 2U);
    EXPECT_EQ(plugin().getBodies(component)[0].getFriction(), 0.0F);
    EXPECT_EQ(plugin().getBodies(component)[1].getFriction(), 0.8F);
    EXPECT_NEAR(dropRay(12.5F, 0.5F).value_or(-1.0F), 1.0F, 0.01F);
}

// A crate that sleeps on a tile falls once the tile leaves its cell, and one on another tile once the whole map leaves its node.
TEST_F(TileMapComponent3DTest, WakesWhatRestsOnATileThatLeaves) {
    const std::shared_ptr<TileMap3D> map = makeMap(app);
    map->fill({0, 0, 0}, {2, 0, 2}, {.tile = 0});
    nodes::Component component = add({});
    plugin().setTileMap(component, map);
    const std::shared_ptr<const physics3d::CollisionShape3D> shape = physics->getBackend().createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {0.5F, 0.5F, 0.5F}}});
    const physics3d::Body crate = physics->addBody({.shape = shape, .position = {1.5F, 0.6F, 1.5F}});
    const physics3d::Body other = physics->addBody({.shape = shape, .position = {0.4F, 0.6F, 0.4F}});
    ASSERT_TRUE(app.frameUntil([&] { return !crate.isAwake() && !other.isAwake(); }));
    EXPECT_NEAR(crate.getPosition().y, 0.5F, 0.03F);

    map->setTile({1, 0, 1}, {});
    EXPECT_TRUE(app.frameUntil([&] { return crate.getPosition().y < -1.0F && !other.isAwake(); }));
    EXPECT_NEAR(other.getPosition().y, 0.5F, 0.03F);

    component.remove();
    EXPECT_TRUE(app.frameUntil([&other] { return other.getPosition().y < -1.0F; }));
}

// A map file brings its tileset with the nodes of a model as tiles, which leave their place in the model behind, and a tileset that changes on disk shows in the maps that hold it.
TEST_F(TileMapComponent3DTest, LoadsAMapWithItsTilesetFromFiles) {
    const nodes::Component component = add({}, {{"map", "levels/hall.tilemap3d"}});
    const std::shared_ptr<TileMap3D> map = plugin().getTileMap(component);
    ASSERT_NE(map, nullptr);
    EXPECT_EQ(map->size(), 4U);
    EXPECT_EQ(map->getTile({2, 0, 0}), (TileMap3D::Tile{.tile = 0}));
    EXPECT_EQ(map->getTile({0, 1, 0}), (TileMap3D::Tile{.tile = 1}));
    look();
    EXPECT_EQ(getCopies(), (std::vector<std::size_t>{1, 3}));
    EXPECT_EQ(plugin().getBodies(component).size(), 1U);

    const Tileset3D::Tile& banner = map->getTileset()->getTile(1);
    EXPECT_EQ(banner.name, "banner");
    EXPECT_EQ(banner.transform.apply({1.0F, 0.0F, 0.0F}), (math::Vec3{2.0F, 1.0F, 0.0F}));

    app.package().setFile("content/levels/kit.tileset3d", test::TestFiles::bytes(R"({"model": "kit.glb", "tiles": [{"name": "banner", "node": "flag"}]})"));
    EXPECT_EQ(app.engine().getAssets().reload("levels/kit.tileset3d").inPlace, 1U);
    look();
    EXPECT_EQ(getCopies(), (std::vector<std::size_t>{1}));
    EXPECT_TRUE(plugin().getBodies(component).empty());
    EXPECT_EQ(map->size(), 4U);
}

// A clone edits cells of its own, and one map serves one component, since it lies at the place of its node.
TEST_F(TileMapComponent3DTest, GivesEachComponentAMapOfItsOwn) {
    const std::shared_ptr<TileMap3D> map = makeMap(app);
    map->setTile({0, 0, 0}, {.tile = 0});
    const nodes::Component first = add({});
    plugin().setTileMap(first, map);
    const nodes3d::Node3D twin = nodes3d::Node3D::from(first.getNode()).clone();
    const std::shared_ptr<TileMap3D> copied = plugin().getTileMap(twin.findComponent(plugin().getTileMapType()));
    ASSERT_NE(copied, nullptr);
    copied->clear();
    EXPECT_EQ(map->size(), 1U);

    EXPECT_THROW(plugin().setTileMap(add({}), map), std::invalid_argument);
}

// An app that leaves out 3D physics still draws its maps, whose tiles then collide with nothing.
TEST_F(TileMapComponent3DTest, DrawsInAnAppWithoutPhysics) {
    const std::map<std::string, std::string> files{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.particles3d", "haylen.physics3d.jolt", "haylen.physics3d"]}})"}};
    test::EngineFixture bare(files);
    ASSERT_EQ(bare.engine().findService<physics3d::Physics3DPlugin>(), nullptr);
    const std::shared_ptr<nodes::World> level = bare.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<graphics3d::RenderWorld3D> drawn = bare.engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*level);
    const auto& terrains = bare.engine().getService<Terrain3DPlugin>();
    const std::shared_ptr<TileMap3D> map = makeMap(bare);
    map->setTile({0, 0, 0}, {.tile = 1});
    const nodes::Component component = level->getTree<nodes3d::NodeTree3D>()->add({}).addComponent(terrains.getTileMapType());
    terrains.setTileMap(component, map);
    bare.frames(1, kStep);
    drawn->prepareParts();
    EXPECT_EQ(drawn->size(), 1U);
    EXPECT_TRUE(terrains.getBodies(component).empty());
}

} // namespace haylen::terrain3d
