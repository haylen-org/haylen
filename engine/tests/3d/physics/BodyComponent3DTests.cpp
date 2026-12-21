#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// Builds bodies from the `body3d` components of 3D nodes on a ground of the physics world of the world of the tree, and checks that their nodes follow them.
class BodyComponent3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = physics().createWorld(*nodesWorld, physics().getDefaultSettings());
        world->addBody({.type = Body::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {400.0F, 1.0F, 400.0F}}}), .position = {0.0F, -0.5F, 0.0F}});
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    }

    [[nodiscard]] physics3d::Physics3DPlugin& physics() {
        return app.engine().getService<physics3d::Physics3DPlugin>();
    }

    nodes::Component addBody(math::Vec3 position, const core::Json& options = core::Json::object()) {
        return tree->add({.position = position}).addComponent(physics().getBodyType(), options);
    }

    // Steps the world and plays a frame after each step, so the late phase places the nodes as the scenes of an app see them.
    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<World> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
};

// A dynamic body falls from its node onto the ground and takes its node with it, and a kinematic body follows its node.
TEST_F(BodyComponent3DTest, MovesTheNodesOfItsBodies) {
    const nodes::Component crate = addBody({0.0F, 4.0F, 0.0F}, {{"shape", "box"}, {"size", {1.0F, 1.0F, 1.0F}}});
    const nodes::Component lift = addBody({5.0F, 1.0F, 0.0F}, {{"type", "kinematic"}, {"shape", "sphere"}});
    EXPECT_FALSE(physics().findBody(crate).has_value());

    run(180);
    const nodes3d::Node3D crateNode = nodes3d::Node3D::from(crate.getNode());
    EXPECT_NEAR(crateNode.getWorldPosition().y, 0.5F, 0.05F);
    const std::optional<Body> body = physics().findBody(crate);
    ASSERT_TRUE(body.has_value());
    EXPECT_NEAR(body->getTransform().position.y, crateNode.getWorldPosition().y, 1e-4F);

    nodes3d::Node3D liftNode = nodes3d::Node3D::from(lift.getNode());
    liftNode.setPosition({5.0F, 2.0F, 0.0F});
    run(3);
    const std::optional<Body> liftBody = physics().findBody(lift);
    ASSERT_TRUE(liftBody.has_value());
    EXPECT_NEAR(liftBody->getTransform().position.y, 2.0F, 1e-3F);
    EXPECT_THROW((void)physics().findBody(tree->add({}).addComponent(physics().getVehicleWheelType())), std::invalid_argument);
}

// Once every body sleeps, a run places no node and allocates nothing however many bodies the tree holds, and a change of the properties builds the body again.
TEST_F(BodyComponent3DTest, LeavesTheNodesOfSleepingBodiesAlone) {
    std::vector<nodes::Component> crates;
    for (int row = 0; row < 20; ++row) {
        for (int column = 0; column < 20; ++column) {
            crates.push_back(addBody({static_cast<float>(column) * 2.0F, 0.5F, static_cast<float>(row) * 2.0F}));
        }
    }

    run(240);
    std::vector<Body> awake;
    world->collectAwakeBodies(awake);
    ASSERT_TRUE(awake.empty());

    nodes3d::Node3D first = nodes3d::Node3D::from(crates.front().getNode());
    first.setPosition({0.0F, 3.0F, 0.0F});
    {
        const test::AllocationTracker tracker;
        tree->getComponents().run(nodes::ComponentType::Phase::LateUpdate, static_cast<float>(kStep));
        EXPECT_EQ(tracker.getTotal(), 0U);
    }
    EXPECT_EQ(first.getWorldPosition().y, 3.0F);

    nodes::Component moved = crates.front();
    moved.set("size", core::Variant::fromVec3({2.0F, 2.0F, 2.0F}));
    run(1);
    const std::optional<Body> rebuilt = physics().findBody(moved);
    ASSERT_TRUE(rebuilt.has_value());
    EXPECT_NEAR(rebuilt->getTransform().position.y, 3.0F, 0.1F);
    EXPECT_THROW(moved.set("friction", core::Variant::fromNumber(std::nan(""))), std::invalid_argument);
}

// A kinematic body that syncs its node carries the node as its velocity moves it, a dynamic body that syncs to its node follows the node through its velocities, and a static body keeps the sync of its type.
TEST_F(BodyComponent3DTest, SyncsTheWayItsPropertyChooses) {
    const nodes::Component cart = addBody({0.0F, 1.0F, 0.0F}, {{"type", "kinematic"}, {"sync", "body"}});
    const nodes::Component held = addBody({5.0F, 2.0F, 0.0F}, {{"sync", "node"}, {"gravityScale", 0.0F}});
    run(1);

    const std::optional<Body> cartBody = physics().findBody(cart);
    ASSERT_TRUE(cartBody.has_value());
    Body moving = *cartBody;
    moving.setLinearVelocity({1.0F, 0.0F, 0.0F});
    run(60);
    EXPECT_NEAR(nodes3d::Node3D::from(cart.getNode()).getWorldPosition().x, 1.0F, 0.05F);

    nodes3d::Node3D hand = nodes3d::Node3D::from(held.getNode());
    hand.setPosition({5.0F, 4.0F, 0.0F});
    run(3);
    const std::optional<Body> heldBody = physics().findBody(held);
    ASSERT_TRUE(heldBody.has_value());
    EXPECT_NEAR(heldBody->getTransform().position.y, 4.0F, 0.05F);
    EXPECT_EQ(hand.getWorldPosition().y, 4.0F);

    nodes::Component ground = addBody({0.0F, 10.0F, 0.0F}, {{"type", "static"}});
    EXPECT_THROW(ground.set("sync", core::Variant::fromString("node")), std::invalid_argument);
}

} // namespace haylen::physics3d
