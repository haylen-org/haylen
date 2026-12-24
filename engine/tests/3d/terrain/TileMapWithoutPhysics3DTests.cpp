#include <gtest/gtest.h>

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/BackendRegistry3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrain3DPlugin.hpp"
#include "haylen/3d/terrain/TileMap3D.hpp"
#include "haylen/3d/terrain/Tileset3D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// An app that removes the plugin of 3D physics, which takes along only the plugins that build on it.
class TileMapWithoutPhysics3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_EQ(app.engine().findService<physics3d::Physics3DPlugin>(), nullptr);
    }

    test::EngineFixture app{std::map<std::string, std::string>{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "engine": {"remove": ["haylen.physics3d"]}})"}}};
    std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<graphics3d::RenderWorld3D> drawn = app.engine().getService<graphics3d::Graphics3DPlugin>().getRenderWorld(*world);
    Terrain3DPlugin& plugin = app.engine().getService<Terrain3DPlugin>();
};

// The app still draws its maps, whose tiles then collide with nothing.
TEST_F(TileMapWithoutPhysics3DTest, DrawsTheTilesWithoutBodies) {
    auto tileset = std::make_shared<Tileset3D>();
    static_cast<void>(tileset->addTile({.name = "block", .mesh = graphics3d::Mesh3D::create(app.engine().getGraphics(), graphics3d::Primitives3D::box({}), {.keepData = true}), .materials = {graphics3d::Material3D::create()}, .collider = Tileset3D::Collider::Box}));
    const auto map = std::make_shared<TileMap3D>(tileset);
    map->setTile({0, 0, 0}, {.tile = 0});
    const nodes::Component component = world->getTree<nodes3d::NodeTree3D>()->add({}).addComponent(plugin.getTileMapType());
    plugin.setTileMap(component, map);

    app.frames(1);
    drawn->prepareParts();
    EXPECT_EQ(drawn->size(), 1U);
    EXPECT_TRUE(plugin.getBodies(component).empty());
}

// The app still draws its terrain, bakes a navigation mesh from it and finds the way over it.
TEST_F(TileMapWithoutPhysics3DTest, DrawsATerrainAndFindsTheWayOverIt) {
    const auto terrain = std::make_shared<Terrain3D>(Terrain3D::Options{.resolution = 65, .size = 64.0F, .height = 40.0F, .chunkCells = 8});
    terrain->setHeights(std::vector<float>(65U * 65U, 3.0F));
    plugin.setTerrain(world->getTree<nodes3d::NodeTree3D>()->add({}).addComponent(plugin.getTerrainType()), terrain);

    // The chunks build on the task pool, which a bounded count of frames waits for.
    constexpr int kBuildFrames = 600;
    for (int frame = 0; frame < kBuildFrames && drawn->size() == 0U; ++frame) {
        app.frames(1);
        drawn->seeParts({.world = drawn, .camera = {}, .viewer = {32.0F, 5.0F, 32.0F}});
        drawn->prepareParts();
    }

    EXPECT_GT(drawn->size(), 0U) << "The terrain never drew.";

    navigation3d::SourceGeometry3D source;
    terrain->addTo(source);
    const std::shared_ptr<navigation3d::Backend3D> backend = app.engine().getService<navigation3d::Navigation3DPlugin>().getBackends().getSelected();
    const navigation3d::NavMesh3D mesh = navigation3d::NavMesh3D::build(*backend, source, {});
    const navigation3d::NavMesh3D::Path path = mesh.findPath({10.0F, 3.0F, 10.0F}, {50.0F, 3.0F, 50.0F});
    EXPECT_EQ(path.status, navigation3d::NavMesh3D::Path::Status::Complete);
}

} // namespace haylen::terrain3d
