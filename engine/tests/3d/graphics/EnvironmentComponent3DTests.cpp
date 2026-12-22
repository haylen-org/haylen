#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Gives the render world of the world of a tree the environment of its `environment3d` components, as the frames of the engine run.
class EnvironmentComponent3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        world = graphics().getRenderWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    }

    [[nodiscard]] Graphics3DPlugin& graphics() {
        return app.engine().getService<Graphics3DPlugin>();
    }

    nodes::Component addEnvironment(const lighting3d::Environment3D& environment, math::Quat rotation) {
        const nodes::Component component = tree->add({.rotation = rotation}).addComponent(graphics().getEnvironmentType());
        graphics().setEnvironment(component, environment);
        return component;
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<RenderWorld3D> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
};

// The first component that is on wins and turns the sky by the whole rotation of its node, a tilt as well as a turn, another one takes over once its node goes off, and the world loses its environment when the last one leaves.
TEST_F(EnvironmentComponent3DTest, GivesItsWorldTheEnvironmentOfTheFirstComponentThatIsOn) {
    const lighting3d::Environment3D studio = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio});
    const lighting3d::Environment3D debug = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Debug});
    const math::Quat tilted = math::Quat::fromAxisAngle(math::Vec3::up(), 0.5F) * math::Quat::fromAxisAngle(math::Vec3::right(), 0.3F);
    const nodes::Component first = addEnvironment(studio, tilted);
    const nodes::Component second = addEnvironment(debug, math::Quat::identity());
    EXPECT_FALSE(world->getEnvironment().has_value());

    app.frames(1);
    ASSERT_TRUE(world->getEnvironment().has_value());
    EXPECT_TRUE(*world->getEnvironment() == studio);
    EXPECT_TRUE(math::Quat::approximately(world->getEnvironmentRotation(), tilted));
    EXPECT_TRUE(graphics().getEnvironment(first) == std::optional(studio));

    nodes::Node firstNode = first.getNode();
    nodes::Node secondNode = second.getNode();
    firstNode.setEnabled(false);
    app.frames(1);
    ASSERT_TRUE(world->getEnvironment().has_value());
    EXPECT_TRUE(*world->getEnvironment() == debug);
    EXPECT_TRUE(world->getEnvironmentRotation() == math::Quat::identity());

    graphics().setEnvironment(second, std::nullopt);
    app.frames(1);
    EXPECT_FALSE(world->getEnvironment().has_value());

    graphics().setEnvironment(second, debug);
    app.frames(1);
    ASSERT_TRUE(world->getEnvironment().has_value());
    firstNode.destroy();
    secondNode.destroy();
    app.frames(1);
    EXPECT_FALSE(world->getEnvironment().has_value());
    EXPECT_THROW(graphics().setEnvironment(tree->add({}).addComponent(graphics().getMeshType()), studio), std::invalid_argument);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

} // namespace haylen::graphics3d
