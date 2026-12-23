#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends3D.hpp"

namespace haylen::navigation3d {

// Carves the mesh of a world, a floor of 20 by 20 meters, with `obstacle3d` components.
class ObstacleComponent3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        world = app.engine().getService<nodes::NodesPlugin>().createWorld();
        tree = world->getTree<nodes3d::NodeTree3D>();
    }

    [[nodiscard]] static std::shared_ptr<NavMesh3D> bake(bool obstacles) {
        SourceGeometry3D source;
        source.addBox({.center = {0.0F, -0.5F, 0.0F}, .rotation = math::Quat::identity(), .halfExtents = {10.0F, 0.5F, 10.0F}});
        NavMeshSettings3D settings;
        settings.obstacles = obstacles;
        settings.tileSize = 19.2F;
        return std::make_shared<NavMesh3D>(NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, settings));
    }

    [[nodiscard]] Navigation3DPlugin& navigation() {
        return app.engine().getService<Navigation3DPlugin>();
    }

    [[nodiscard]] nodes3d::Node3D addObstacle(math::Vec3 position, const core::Json& options) {
        const nodes3d::Node3D node = tree->add({.position = position});
        static_cast<void>(node.addComponent(navigation().getObstacleType(), options));
        return node;
    }

    // Carves what changed, whose tiles rebuild in jobs.
    void settle(const NavMesh3D& mesh) {
        app.frames(1);
        ASSERT_TRUE(app.frameUntil([&mesh] { return mesh.isUpToDate(); })) << "The tiles did not rebuild in time.";
    }

    // Tells whether the mesh holds ground at a point.
    [[nodiscard]] static bool isOpen(const NavMesh3D& mesh, math::Vec3 point) {
        return mesh.findNearest(point, {.searchExtents = {0.1F, 1.0F, 0.1F}}).has_value();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
};

// A move of the origin of the tree bakes nothing again, and an obstacle that moves afterwards carves the place in the world where it stands.
TEST_F(ObstacleComponent3DTest, StaysOnTheMeshAsTheOriginMoves) {
    const std::shared_ptr<NavMesh3D> mesh = bake(true);
    navigation().setMesh(*world, mesh);
    nodes3d::Node3D crate = addObstacle({0.0F, 0.0F, 0.0F}, {{"radius", 1.0F}});
    settle(*mesh);
    ASSERT_FALSE(isOpen(*mesh, {0.0F, 0.0F, 0.0F}));

    tree->shiftOrigin({2048.0, 0.0, 64.0});
    app.frames(1);
    EXPECT_TRUE(mesh->isUpToDate());
    EXPECT_FALSE(isOpen(*mesh, {0.0F, 0.0F, 0.0F}));

    crate.setWorldPosition(tree->toLocal({5.0, 0.0, 5.0}));
    settle(*mesh);
    EXPECT_FALSE(isOpen(*mesh, {5.0F, 0.0F, 5.0F}));
    EXPECT_TRUE(isOpen(*mesh, {0.0F, 0.0F, 0.0F}));
}

// The ground under an obstacle closes, follows its node as it moves and turns, and opens again once the node is off or gone.
TEST_F(ObstacleComponent3DTest, CarvesTheMeshAroundItsNode) {
    const std::shared_ptr<NavMesh3D> mesh = bake(true);
    navigation().setMesh(*world, mesh);
    nodes3d::Node3D wall = addObstacle({0.0F, 0.0F, 0.0F}, {{"shape", "box"}, {"halfExtents", {4.0F, 1.0F, 0.5F}}});
    settle(*mesh);
    EXPECT_FALSE(isOpen(*mesh, {3.0F, 0.0F, 0.0F}));
    EXPECT_TRUE(isOpen(*mesh, {0.0F, 0.0F, 3.0F}));

    wall.setWorldRotation(math::Quat::fromAxisAngle(math::Vec3::up(), 1.5707964F));
    settle(*mesh);
    EXPECT_TRUE(isOpen(*mesh, {3.0F, 0.0F, 0.0F}));
    EXPECT_FALSE(isOpen(*mesh, {0.0F, 0.0F, 3.0F}));

    wall.setWorldPosition({6.0F, 0.0F, 0.0F});
    settle(*mesh);
    EXPECT_TRUE(isOpen(*mesh, {0.0F, 0.0F, 3.0F}));
    EXPECT_FALSE(isOpen(*mesh, {6.0F, 0.0F, 3.0F}));

    wall.setEnabled(false);
    settle(*mesh);
    EXPECT_TRUE(isOpen(*mesh, {6.0F, 0.0F, 3.0F}));

    wall.setEnabled(true);
    settle(*mesh);
    EXPECT_FALSE(isOpen(*mesh, {6.0F, 0.0F, 3.0F}));
    wall.destroy();
    settle(*mesh);
    EXPECT_TRUE(isOpen(*mesh, {6.0F, 0.0F, 3.0F}));
}

} // namespace haylen::navigation3d
