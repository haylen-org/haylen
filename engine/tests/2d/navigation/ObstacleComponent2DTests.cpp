#include <gtest/gtest.h>

#include <memory>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/NavMeshBackends2D.hpp"

namespace haylen::navigation2d {

// Carves the mesh of a world, a floor of 800 by 800 units, with `obstacle2d` components.
class ObstacleComponent2DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        world = app.engine().getService<nodes::NodesPlugin>().createWorld();
        tree = world->getTree<nodes2d::NodeTree2D>();
        SourceGeometry2D source;
        source.addBox({0.0F, 0.0F}, {400.0F, 400.0F});
        mesh = std::make_shared<NavMesh2D>(NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, {.tileSize = 320.0F}));
        static_cast<void>(app.engine().getService<Navigation2DPlugin>().setMesh(*world, mesh));
    }

    [[nodiscard]] nodes2d::Node2D addObstacle(math::Vec2 position, const core::Json& options) {
        const nodes2d::Node2D node = tree->add({.position = position});
        static_cast<void>(node.addComponent(app.engine().getService<Navigation2DPlugin>().getObstacleType(), options));
        return node;
    }

    // Carves what changed, whose tiles rebuild in jobs.
    void settle() {
        app.frames(1);
        ASSERT_TRUE(app.frameUntil([this] { return mesh->isUpToDate(); })) << "The tiles did not rebuild in time.";
    }

    // Tells whether the mesh holds ground at a point.
    [[nodiscard]] bool isOpen(math::Vec2 point) const {
        return mesh->findNearest(point, {.searchExtents = {2.0F, 2.0F}}).has_value();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> world;
    std::shared_ptr<nodes2d::NodeTree2D> tree;
    std::shared_ptr<NavMesh2D> mesh;
};

// The ground under an obstacle closes, follows its node as it moves and turns, and opens again once the node is off or gone.
TEST_F(ObstacleComponent2DTest, CarvesTheMeshAroundItsNode) {
    nodes2d::Node2D wall = addObstacle({0.0F, 0.0F}, {{"shape", "box"}, {"halfExtents", {160.0F, 20.0F}}});
    settle();
    EXPECT_FALSE(isOpen({120.0F, 0.0F}));
    EXPECT_TRUE(isOpen({0.0F, 120.0F}));

    wall.setWorldRotation(1.5707964F);
    settle();
    EXPECT_TRUE(isOpen({120.0F, 0.0F}));
    EXPECT_FALSE(isOpen({0.0F, 120.0F}));

    wall.setWorldPosition({240.0F, 0.0F});
    settle();
    EXPECT_TRUE(isOpen({0.0F, 120.0F}));
    EXPECT_FALSE(isOpen({240.0F, 120.0F}));

    wall.setEnabled(false);
    settle();
    EXPECT_TRUE(isOpen({240.0F, 120.0F}));

    wall.setEnabled(true);
    settle();
    EXPECT_FALSE(isOpen({240.0F, 120.0F}));
    wall.destroy();
    settle();
    EXPECT_TRUE(isOpen({240.0F, 120.0F}));
}

// A polygon stands around its node at the points of its property and turns with it.
TEST_F(ObstacleComponent2DTest, CarvesAPolygonAtThePointsOfItsNode) {
    nodes2d::Node2D ramp = addObstacle({0.0F, 0.0F}, {{"shape", "polygon"}, {"points", {{0.0F, -40.0F}, {200.0F, 0.0F}, {0.0F, 40.0F}}}});
    settle();
    EXPECT_FALSE(isOpen({100.0F, 0.0F}));
    EXPECT_TRUE(isOpen({-100.0F, 0.0F}));

    ramp.setWorldRotation(3.1415927F);
    settle();
    EXPECT_TRUE(isOpen({100.0F, 0.0F}));
    EXPECT_FALSE(isOpen({-100.0F, 0.0F}));
}

} // namespace haylen::navigation2d
