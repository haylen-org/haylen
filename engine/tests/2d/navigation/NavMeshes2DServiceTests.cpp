#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "PatrolPlugin.h"
#include "haylen/2d/navigation/Agents2DClient.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavMeshes2DClient.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/assets/AssetsClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::navigation2d {

// Plugins of every language reach the meshes and the crowds of 2D that somebody hands over through `haylen.navigation2d.NavMeshes2D`, such as the patrols of a plugin of C.
class NavMeshes2DServiceTest : public ::testing::Test {
  protected:
    // A room of 400 by 400 units around the origin.
    [[nodiscard]] static std::shared_ptr<NavMesh2D> bake() {
        SourceGeometry2D source;
        source.addBox({0.0F, 0.0F}, {200.0F, 200.0F});
        return std::make_shared<NavMesh2D>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, NavMeshSettings2D()));
    }

    template <typename T> [[nodiscard]] HaylenInstance getInstance(T* object) {
        return {.type = app.engine().getTypes().get<T>().getId(), .pointer = object};
    }

    [[nodiscard]] HaylenResult join(HaylenInstance walked, HaylenInstance crossed, float& length) {
        const HaylenObject patrols = app.engine().findObject(core::Names::intern(TEST_PATROLS_SERVICE));
        return static_cast<const TestPatrolsTable*>(patrols.table)->join2D(patrols.self, walked, crossed, {-100.0F, 0.0F}, {100.0F, 0.0F}, &length, &failure);
    }

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-patrols", .entry = &haylen_plugin_c_patrols}}}};
    std::shared_ptr<NavMesh2D> mesh = bake();
    std::shared_ptr<Crowd2D> crowd = std::make_shared<Crowd2D>(*mesh);
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

// The mesh comes from its file through the assets of the contract, as a plugin loads it, or from the app.
TEST_F(NavMeshes2DServiceTest, APluginAsksTheMeshForAWayAndPutsAnAgentOnIt) {
    float length = 0.0F;
    app.package().setFile("content/levels/room.navmesh2d", mesh->encode());
    const auto assets = app.engine().getClient<assets::AssetsClient>();
    const HaylenHandle room = assets.load("", "levels/room.navmesh2d", {}, 0);
    ASSERT_EQ(join(assets.getValue(room), getInstance(crowd.get()), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 200.0F, 0.1F);
    assets.release(room);
    static_cast<void>(crowd->removeAgent(crowd->getAgents().front()));

    length = 0.0F;
    ASSERT_EQ(join(getInstance(mesh.get()), getInstance(crowd.get()), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 200.0F, 0.1F);

    // The plugin released what it shared, so the app alone holds its mesh and its crowd again.
    EXPECT_EQ(mesh.use_count(), 1);
    EXPECT_EQ(crowd.use_count(), 1);
    ASSERT_EQ(crowd->getAgentCount(), 1U);
    for (int step = 0; step < 40; ++step) {
        crowd->step(0.1F);
    }

    EXPECT_LT(math::Vec2::distance(crowd->getPosition(crowd->getAgents().front()), {100.0F, 0.0F}), 10.0F);
}

// A plugin that bakes a mesh hands it to scripts and C++ as the object that they take, with the crowd that it made for it.
TEST_F(NavMeshes2DServiceTest, HandsOutTheMeshAndTheCrowdThatAPluginMade) {
    const std::array<float, 8> points{-200.0F, -200.0F, 200.0F, -200.0F, 200.0F, 200.0F, -200.0F, 200.0F};
    const std::array<std::uint32_t, 1> polygons{4};
    const std::array<std::uint32_t, 1> areas{1};
    const std::array<HaylenString, 1> names{core::ContractValues::toC(std::string_view("ground"))};
    const Backend2DClient backend = app.engine().getClient<Backends2DClient>().find("delaunay");
    const NavMesh2DClient baked = backend.bake({.areas = names, .points = points, .polygons = polygons, .polygonAreas = areas}, {.tileSize = 512.0F, .maxObstacles = 16});
    const Crowd2DClient walkers = baked.createCrowd({.maxAgents = 8, .maxAgentRadius = 16.0F, .pathBudget = 100});

    const auto meshes = app.engine().getClient<NavMeshes2DClient>();
    float length = 0.0F;
    ASSERT_EQ(join(meshes.getInstance(baked), meshes.getCrowdInstance(walkers), length), HAYLEN_RESULT_OK) << message;
    EXPECT_NEAR(length, 200.0F, 0.1F);
    EXPECT_EQ(static_cast<const Crowd2D*>(meshes.getCrowdInstance(walkers).pointer)->getAgentCount(), 1U);
    walkers.release();
    baked.release();
}

// A plugin gives the world of a tree a mesh that it holds, sends the agent of a node over it and takes the mesh away again.
TEST_F(NavMeshes2DServiceTest, GivesAWorldItsMeshAndSendsTheAgentOfANode) {
    const std::shared_ptr<nodes::World> world = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D guard = tree->add({.position = {-100.0F, 0.0F}});
    static_cast<void>(guard.addComponent(app.engine().getService<Navigation2DPlugin>().getAgentType()));

    const auto meshes = app.engine().getClient<NavMeshes2DClient>();
    const NavMesh2DClient shared = meshes.fromInstance(getInstance(mesh.get()));
    meshes.setMesh(tree->getKey(), "", shared, {.maxAgents = 8, .maxAgentRadius = 16.0F, .pathBudget = 100});
    shared.release();
    const auto agents = app.engine().getClient<Agents2DClient>();
    ASSERT_TRUE(agents.walkTo(tree->getKey(), guard.getKey(), {100.0F, 0.0F}));
    app.frames(30, 1.0 / 60.0);
    const Agents2DClient::Facts facts = agents.getFacts(tree->getKey(), guard.getKey());
    EXPECT_TRUE(facts.joined);
    EXPECT_TRUE(facts.hasTarget);
    EXPECT_GT(facts.velocity.x, 0.0F);
    const Crowd2DClient walkers = meshes.findCrowd(tree->getKey(), "");
    EXPECT_EQ(meshes.getCrowdInstance(walkers).pointer, app.engine().getService<Navigation2DPlugin>().findCrowd(*world).get());
    walkers.release();

    meshes.setMesh(tree->getKey(), "", {}, {});
    app.frames(1);
    EXPECT_FALSE(agents.getFacts(tree->getKey(), guard.getKey()).joined);
    EXPECT_THROW(static_cast<void>(meshes.find(tree->getKey(), "")), core::ContractError);
}

TEST_F(NavMeshes2DServiceTest, RefusesAnObjectOfAnotherType) {
    float length = 0.0F;
    EXPECT_EQ(join(getInstance(crowd.get()), getInstance(crowd.get()), length), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(message, "The object is no navigation mesh. Pass an object of the registered type \"NavMesh2D\".");
}

} // namespace haylen::navigation2d
