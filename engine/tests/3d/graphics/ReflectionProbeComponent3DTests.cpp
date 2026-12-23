#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Keeps the probes of the `reflectionProbe3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class ReflectionProbeComponent3DTest : public ::testing::Test {
  protected:
    using Probe = lighting3d::ReflectionProbe3D;

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// A probe joins the world in the next frame around its node, whose scale stretches its box and the offset of its capture, follows its node, hides while its node is off or scaled to nothing and leaves with its node.
TEST_F(ReflectionProbeComponent3DTest, LightsAroundItsNodeWhileItsNodeIsOn) {
    nodes3d::Node3D node = tree->add({.position = {0.0F, 2.0F, 0.0F}, .scale = {2.0F, 1.0F, 3.0F}});
    static_cast<void>(node.addComponent(graphics().getReflectionProbeType(), {{"size", {4.0, 3.0, 2.0}}, {"captureOffset", {0.5, 0.0, 0.0}}, {"update", "move"}, {"resolution", 64}, {"priority", 3}}));
    app.frames(1);
    ASSERT_EQ(world->getReflectionProbeCount(), 1U);
    const Probe placed = world->getReflectionProbes()[0].probe;
    EXPECT_EQ(placed.position, (math::Vec3{0.0F, 2.0F, 0.0F}));
    EXPECT_EQ(placed.size, (math::Vec3{8.0F, 3.0F, 6.0F}));
    EXPECT_EQ(placed.captureOffset, (math::Vec3{1.0F, 0.0F, 0.0F}));
    EXPECT_EQ(placed.update, Probe::Update::Move);
    EXPECT_EQ(placed.resolution, 64);
    EXPECT_EQ(placed.priority, 3);
    EXPECT_TRUE(placed.visible);

    node.setPosition({3.0F, 2.0F, 0.0F});
    app.frames(1);
    EXPECT_FLOAT_EQ(world->getReflectionProbes()[0].probe.position.x, 3.0F);

    node.setScale({1.0F, 0.0F, 1.0F});
    app.frames(1);
    EXPECT_FALSE(world->getReflectionProbes()[0].probe.visible);
    node.setScale({1.0F, 1.0F, 1.0F});
    node.setEnabled(false);
    app.frames(1);
    EXPECT_FALSE(world->getReflectionProbes()[0].probe.visible);

    node.destroy();
    app.frames(1);
    EXPECT_EQ(world->getReflectionProbeCount(), 0U);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

// Options that fail keep the probe that the component had, an environment made in code stays through a change of another property and reaches the copy of its node, and a refresh reaches the probe of its own node alone.
TEST_F(ReflectionProbeComponent3DTest, KeepsItsOptionsAndItsEnvironmentAndRefreshes) {
    const nodes3d::Node3D node = tree->add({});
    nodes::Component probe = node.addComponent(graphics().getReflectionProbeType());
    const lighting3d::Environment3D sky = lighting3d::Environment3D::create({.resolution = 16});
    graphics().setReflectionProbe(probe, {.priority = 2, .environment = sky});
    probe.set("boxProjection", core::Variant::of(false));
    EXPECT_EQ(graphics().getReflectionProbe(probe).environment, sky);
    EXPECT_FALSE(graphics().getReflectionProbe(probe).boxProjection);

    EXPECT_THROW(graphics().setReflectionProbe(probe, {.resolution = 100}), std::invalid_argument);
    EXPECT_THROW(graphics().setReflectionProbe(tree->add({}).addComponent(graphics().getLightType()), {}), std::invalid_argument);
    EXPECT_EQ(graphics().getReflectionProbe(probe).priority, 2);

    static_cast<void>(node.clone());
    app.frames(1);
    ASSERT_EQ(world->getReflectionProbeCount(), 2U);
    EXPECT_EQ(world->getReflectionProbes()[1].probe.environment, sky);

    graphics().refreshReflectionProbe(probe);
    EXPECT_EQ(world->getReflectionProbes()[0].refreshes, 1U);
    EXPECT_EQ(world->getReflectionProbes()[1].refreshes, 0U);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
