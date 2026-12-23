#include <gtest/gtest.h>

#include <array>
#include <memory>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/LightHarmonics3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Keeps the grids of the `lightProbeGrid3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class LightProbeGridComponent3DTest : public ::testing::Test {
  protected:
    using Grid = lighting3d::LightProbeGrid3D;

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// The box of a grid lies around its node, whose scale stretches it, and hides and leaves with the node.
TEST_F(LightProbeGridComponent3DTest, FillsTheBoxAroundItsNodeWhileItsNodeIsOn) {
    nodes3d::Node3D node = tree->add({.position = {0.0F, 2.0F, 0.0F}, .scale = {2.0F, 1.0F, 3.0F}});
    static_cast<void>(node.addComponent(graphics().getLightProbeGridType(), {{"size", {4.0, 3.0, 2.0}}, {"counts", {4, 2, 3}}, {"update", "move"}, {"bounces", 3}}));
    app.frames(1);
    ASSERT_EQ(world->getLightProbeGridCount(), 1U);
    const Grid placed = world->getLightProbeGrids()[0].grid;
    EXPECT_EQ(placed.position, (math::Vec3{0.0F, 2.0F, 0.0F}));
    EXPECT_EQ(placed.size, (math::Vec3{8.0F, 3.0F, 6.0F}));
    EXPECT_EQ(placed.counts, (std::array{4, 2, 3}));
    EXPECT_EQ(placed.update, Grid::Update::Move);
    EXPECT_EQ(placed.bounces, 3);

    node.setEnabled(false);
    app.frames(1);
    EXPECT_FALSE(world->getLightProbeGrids()[0].grid.visible);

    node.destroy();
    app.frames(1);
    EXPECT_EQ(world->getLightProbeGridCount(), 0U);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

// Baked probes stay with a component through a change of another property and reach the copy of its node, counts that no grid holds change nothing, and a refresh reaches the grid of its own node alone.
TEST_F(LightProbeGridComponent3DTest, KeepsItsBakedProbesAndRefreshes) {
    const nodes3d::Node3D node = tree->add({});
    nodes::Component grid = node.addComponent(graphics().getLightProbeGridType());
    const lighting3d::LightProbes3D probes({.harmonics = std::vector<lighting3d::LightHarmonics3D>(8)});
    graphics().setLightProbeGrid(grid, {.priority = 2, .probes = probes});
    grid.set("intensity", core::Variant::of(0.5F));
    EXPECT_EQ(graphics().getLightProbeGrid(grid).probes, probes);

    EXPECT_THROW(grid.set("counts", core::Variant::of(math::Vec3{1.0F, 2.0F, 2.0F})), std::invalid_argument);
    EXPECT_THROW(graphics().setLightProbeGrid(tree->add({}).addComponent(graphics().getLightType()), {}), std::invalid_argument);
    EXPECT_EQ(graphics().getLightProbeGrid(grid).priority, 2);

    static_cast<void>(node.clone());
    app.frames(1);
    ASSERT_EQ(world->getLightProbeGridCount(), 2U);
    EXPECT_EQ(world->getLightProbeGrids()[1].grid.probes, probes);

    graphics().refreshLightProbeGrid(grid);
    EXPECT_EQ(world->getLightProbeGrids()[0].refreshes, 1U);
    EXPECT_EQ(world->getLightProbeGrids()[1].refreshes, 0U);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
