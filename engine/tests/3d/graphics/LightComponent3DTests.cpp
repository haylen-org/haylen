#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shines the lights of the `light3d` components of a tree in the render world of its world at their nodes, as the frames of the engine run.
class LightComponent3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world = graphics().getRenderWorld(*nodesWorld);
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
};

// A light joins the world in the next frame at the world position of its node, shines along the negative z axis of its node, follows its node, goes dark while its node is off and leaves with its node, and options that fail keep the light it had.
TEST_F(LightComponent3DTest, ShinesAtItsNodeWhileItsNodeIsOn) {
    nodes3d::Node3D node = tree->add({.position = {0.0F, 2.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kHalfPi)});
    const nodes::Component light = node.addComponent(graphics().getLightType(), {{"type", "spot"}, {"intensity", 5.0}, {"range", 8.0}});
    EXPECT_EQ(world->getLightCount(), 0U);

    app.frames(1);
    ASSERT_EQ(world->getLightCount(), 1U);
    const lighting3d::Light3D& shining = world->getLights()[0];
    EXPECT_EQ(shining.type, lighting3d::Light3D::Type::Spot);
    EXPECT_EQ(shining.intensity, 5.0F);
    EXPECT_EQ(shining.range, 8.0F);
    EXPECT_EQ(shining.position, (math::Vec3{0.0F, 2.0F, 0.0F}));
    EXPECT_NEAR(shining.direction.y, -1.0F, 1e-5F);
    EXPECT_TRUE(shining.visible);

    node.setPosition({3.0F, 2.0F, 0.0F});
    app.frames(1);
    EXPECT_EQ(world->getLights()[0].position.x, 3.0F);

    EXPECT_THROW(graphics().setLight(light, {.range = 0.0F}), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(tree->add({}).addComponent(graphics().getLightType(), {{"range", -1.0}})), std::invalid_argument);
    EXPECT_EQ(graphics().getLight(light).range, 8.0F);

    node.setEnabled(false);
    app.frames(1);
    ASSERT_EQ(world->getLightCount(), 1U);
    EXPECT_FALSE(world->getLights()[0].visible);

    node.destroy();
    app.frames(1);
    EXPECT_EQ(world->getLightCount(), 0U);
    EXPECT_THROW(graphics().setLight(tree->add({}).addComponent(graphics().getMeshType()), {}), std::invalid_argument);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
