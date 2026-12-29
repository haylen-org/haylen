#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/BodyEvents3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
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
        world->addBody({.type = Body3D::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {400.0F, 1.0F, 400.0F}}}), .position = {0.0F, -0.5F, 0.0F}});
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
    std::shared_ptr<PhysicsWorld3D> world;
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
    const std::optional<Body3D> body = physics().findBody(crate);
    ASSERT_TRUE(body.has_value());
    EXPECT_NEAR(body->getTransform().position.y, crateNode.getWorldPosition().y, 1e-4F);

    nodes3d::Node3D liftNode = nodes3d::Node3D::from(lift.getNode());
    liftNode.setPosition({5.0F, 2.0F, 0.0F});
    run(3);
    const std::optional<Body3D> liftBody = physics().findBody(lift);
    ASSERT_TRUE(liftBody.has_value());
    EXPECT_NEAR(liftBody->getTransform().position.y, 2.0F, 1e-3F);
    EXPECT_THROW(static_cast<void>(physics().findBody(tree->add({}).addComponent(physics().getVehicleWheelType()))), std::invalid_argument);
}

// Once every body sleeps, a run places no node and allocates nothing however many bodies the tree holds, and a change of the properties builds the body again.
TEST_F(BodyComponent3DTest, LeavesTheNodesOfSleepingBodiesAlone) {
    std::vector<nodes::Component> crates;
    for (int row = 0; row < 5; ++row) {
        for (int column = 0; column < 5; ++column) {
            crates.push_back(addBody({static_cast<float>(column) * 2.0F, 0.5F, static_cast<float>(row) * 2.0F}));
        }
    }

    run(240);
    std::vector<Body3D> awake;
    world->collectAwakeBodies(awake);
    ASSERT_TRUE(awake.empty());

    {
        const test::AllocationTracker tracker;
        tree->getComponents().run(nodes::Phase::LateUpdate, static_cast<float>(kStep));
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    // A place that the app gives a node stays, since its body goes there.
    nodes3d::Node3D first = nodes3d::Node3D::from(crates.front().getNode());
    first.setPosition({0.0F, 3.0F, 0.0F});
    tree->getComponents().run(nodes::Phase::LateUpdate, static_cast<float>(kStep));
    EXPECT_EQ(first.getWorldPosition().y, 3.0F);

    nodes::Component moved = crates.front();
    moved.set("size", core::Variant::fromVec3({2.0F, 2.0F, 2.0F}));
    run(1);
    const std::optional<Body3D> rebuilt = physics().findBody(moved);
    ASSERT_TRUE(rebuilt.has_value());
    EXPECT_NEAR(rebuilt->getTransform().position.y, 3.0F, 0.1F);
    EXPECT_THROW(moved.set("friction", core::Variant::fromNumber(std::nan(""))), std::invalid_argument);
}

// A place that the app gives the node of a dynamic body, asleep or in flight, takes the body there, which goes on from it.
TEST_F(BodyComponent3DTest, TeleportsTheBodyWhoseNodeTheAppPlaces) {
    const nodes::Component crate = addBody({0.0F, 0.5F, 0.0F});
    nodes3d::Node3D node = nodes3d::Node3D::from(crate.getNode());
    run(240);
    std::optional<Body3D> body = physics().findBody(crate);
    ASSERT_TRUE(body.has_value());
    ASSERT_FALSE(body->isAwake());

    node.setPosition({4.0F, 8.0F, 0.0F});
    app.frames(1, kStep);
    EXPECT_NEAR(body->getPosition().x, 4.0F, 1e-3F);
    EXPECT_NEAR(body->getPosition().y, 8.0F, 1e-3F);
    run(20);
    EXPECT_LT(node.getWorldPosition().y, 7.9F);
    EXPECT_NEAR(node.getWorldPosition().y, body->getPosition().y, 1e-3F);

    const float speed = body->getLinearVelocity().y;
    ASSERT_LT(speed, -1.0F);
    node.setWorldPosition({-4.0F, 6.0F, 2.0F});
    app.frames(1, kStep);
    EXPECT_NEAR(body->getPosition().z, 2.0F, 1e-3F);
    EXPECT_NEAR(body->getLinearVelocity().y, speed, 1e-3F);
}

// A display four times as fast as the steps moves the node four times before each of them, and the body arrives where the node stood last instead of running past it.
TEST_F(BodyComponent3DTest, FollowsItsNodeOnAFastDisplay) {
    const nodes::Component lift = addBody({0.0F, 1.0F, 0.0F}, {{"type", "kinematic"}});
    run(1);
    const std::optional<Body3D> body = physics().findBody(lift);
    ASSERT_TRUE(body.has_value());

    nodes3d::Node3D node = nodes3d::Node3D::from(lift.getNode());
    for (int step = 1; step <= 60; ++step) {
        for (int frame = 1; frame <= 4; ++frame) {
            node.setPosition({static_cast<float>(step) * 0.1F + static_cast<float>(frame) * 0.025F, 1.0F, 0.0F});
            app.frames(1, kStep / 4.0);
        }

        world->step(static_cast<float>(kStep));
        ASSERT_NEAR(body->getPosition().x, node.getWorldPosition().x, 1e-3F) << "Step " << step;
    }
}

// The body of a node that is off neither moves nor is hit, what lay on it falls, and it comes back at rest where its node stands.
TEST_F(BodyComponent3DTest, LeavesTheSimulationWhileItsNodeIsOff) {
    const nodes::Component crate = addBody({0.0F, 40.0F, 0.0F});
    const nodes::Component lift = addBody({10.0F, 5.0F, 0.0F}, {{"type", "kinematic"}});
    const nodes::Component shelf = addBody({20.0F, 5.0F, 0.0F}, {{"type", "static"}, {"size", {2.0F, 0.2F, 2.0F}}});
    const nodes::Component book = addBody({20.0F, 5.35F, 0.0F}, {{"size", {0.5F, 0.5F, 0.5F}}});
    nodes3d::Node3D liftNode = nodes3d::Node3D::from(lift.getNode());
    for (int step = 1; step <= 120; ++step) {
        liftNode.setPosition({10.0F, 5.0F + static_cast<float>(step) * 0.05F, 0.0F});
        run(1);
    }

    nodes3d::Node3D crateNode = nodes3d::Node3D::from(crate.getNode());
    const std::optional<Body3D> crateBody = physics().findBody(crate);
    const std::optional<Body3D> liftBody = physics().findBody(lift);
    const std::optional<Body3D> bookBody = physics().findBody(book);
    ASSERT_TRUE(crateBody && liftBody && bookBody);
    ASSERT_LT(crateBody->getLinearVelocity().y, -5.0F);
    ASSERT_FALSE(bookBody->isAwake());

    crateNode.setEnabled(false);
    liftNode.setEnabled(false);
    nodes3d::Node3D::from(shelf.getNode()).setEnabled(false);
    run(1);
    const math::Vec3 left = crateBody->getPosition();
    const math::Vec3 liftLeft = liftBody->getPosition();
    run(120);
    EXPECT_EQ(crateBody->getPosition(), left);
    EXPECT_EQ(liftBody->getPosition(), liftLeft);
    EXPECT_FALSE(world->raycast({.origin = left + math::Vec3{0.0F, 5.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 6.0F}).has_value());
    EXPECT_NEAR(bookBody->getPosition().y, 0.25F, 0.05F);

    crateNode.setPosition({-10.0F, 30.0F, 0.0F});
    crateNode.setEnabled(true);
    run(1);
    EXPECT_EQ(crateBody->getPosition(), (math::Vec3{-10.0F, 30.0F, 0.0F}));
    EXPECT_EQ(crateBody->getLinearVelocity(), math::Vec3{});
    run(30);
    EXPECT_LT(crateNode.getWorldPosition().y, 29.5F);
}

// A parent scaled to nothing has no place for the node of a body, so the node waits and takes the place of its body once the parent grows, also after the body fell asleep.
TEST_F(BodyComponent3DTest, PlacesItsNodeOnceItsParentGrowsFromNothing) {
    nodes3d::Node3D parent = tree->add({});
    const nodes3d::Node3D node = parent.add({.position = {0.0F, 2.0F, 0.0F}});
    node.addComponent(physics().getBodyType());
    run(1);
    parent.setScale(math::Vec3{});
    run(180);
    parent.setScale({1.0F, 1.0F, 1.0F});
    run(1);
    EXPECT_NEAR(node.getWorldPosition().y, 0.5F, 0.05F);
}

// A kinematic body that syncs its node carries the node as its velocity moves it, a dynamic body that syncs to its node follows the node through its velocities, and a static body keeps the sync of its type.
TEST_F(BodyComponent3DTest, SyncsTheWayItsPropertyChooses) {
    const nodes::Component cart = addBody({0.0F, 1.0F, 0.0F}, {{"type", "kinematic"}, {"sync", "body"}});
    const nodes::Component held = addBody({5.0F, 2.0F, 0.0F}, {{"sync", "node"}, {"gravityScale", 0.0F}});
    run(1);

    const std::optional<Body3D> cartBody = physics().findBody(cart);
    ASSERT_TRUE(cartBody.has_value());
    Body3D moving = *cartBody;
    moving.setLinearVelocity({1.0F, 0.0F, 0.0F});
    run(60);
    EXPECT_NEAR(nodes3d::Node3D::from(cart.getNode()).getWorldPosition().x, 1.0F, 0.05F);

    nodes3d::Node3D hand = nodes3d::Node3D::from(held.getNode());
    hand.setPosition({5.0F, 4.0F, 0.0F});
    run(3);
    const std::optional<Body3D> heldBody = physics().findBody(held);
    ASSERT_TRUE(heldBody.has_value());
    EXPECT_NEAR(heldBody->getTransform().position.y, 4.0F, 0.05F);
    EXPECT_EQ(hand.getWorldPosition().y, 4.0F);

    nodes::Component ground = addBody({0.0F, 10.0F, 0.0F}, {{"type", "static"}});
    EXPECT_THROW(ground.set("sync", core::Variant::fromString("node")), std::invalid_argument);
}

// A body component hears the contacts and the sensors of its body from its own side with the node of the other body, a body that no component built has no node, and a slot that removes a node of the step leaves the other slots their events.
TEST_F(BodyComponent3DTest, TellsWhatItsBodyMeets) {
    using Kind = BodyEvents3D::Kind;
    const nodes::Component plate = addBody({0.0F, 2.0F, 0.0F}, {{"type", "static"}, {"shape", "box"}, {"size", {4.0F, 1.0F, 4.0F}}});
    const nodes::Component crate = addBody({0.0F, 3.2F, 0.0F}, {{"shape", "box"}, {"size", {1.0F, 1.0F, 1.0F}}});
    const nodes::Component zone = addBody({0.0F, 2.8F, 0.0F}, {{"type", "static"}, {"shape", "box"}, {"size", {4.0F, 0.2F, 4.0F}}, {"sensor", true}});
    const nodes::Component loose = addBody({20.0F, 0.6F, 0.0F});
    nodes3d::Node3D plateNode = nodes3d::Node3D::from(plate.getNode());
    std::vector<BodyEvents3D::Event> crateMeets;
    std::vector<BodyEvents3D::Event> plateMeets;
    std::vector<BodyEvents3D::Event> looseMeets;
    std::vector<nodes3d::Node3D> visitors;
    // clang-format off
    BodyEvents3D(crate).onEvent(Kind::ContactBegin, [&crateMeets, &plateNode](const BodyEvents3D::Event& event) {
        crateMeets.push_back(event);
        plateNode.destroy();
    });
    BodyEvents3D(plate).onEvent(Kind::ContactBegin, [&plateMeets](const BodyEvents3D::Event& event) {
        plateMeets.push_back(event);
    });
    BodyEvents3D(loose).onEvent(Kind::ContactBegin, [&looseMeets](const BodyEvents3D::Event& event) {
        looseMeets.push_back(event);
    });
    BodyEvents3D(zone).onEvent(Kind::SensorBegin, [&visitors](const BodyEvents3D::Event& event) {
        visitors.push_back(event.node);
    });
    // clang-format on

    for (int step = 0; step < 60 && crateMeets.empty(); ++step) {
        run(1);
    }

    ASSERT_EQ(crateMeets.size(), 1U);
    ASSERT_EQ(plateMeets.size(), 1U);
    EXPECT_EQ(plateMeets.front().node, crate.getNode());
    EXPECT_LT(crateMeets.front().contact.normal.y, -0.9F);
    EXPECT_GT(plateMeets.front().contact.normal.y, 0.9F);
    ASSERT_EQ(looseMeets.size(), 1U);
    EXPECT_FALSE(looseMeets.front().node.isValid());
    ASSERT_EQ(visitors.size(), 1U);
    EXPECT_EQ(visitors.front(), crate.getNode());
    EXPECT_THROW(BodyEvents3D(tree->add({}).addComponent(physics().getVehicleWheelType())), std::invalid_argument);
}

// The bodies of a tree move with its origin, so a crate at rest far from zero rests on, and no step of the world has its bodies moved under it.
TEST_F(BodyComponent3DTest, MovesItsBodiesWithTheOriginOfTheTree) {
    const nodes::Component crate = addBody({150.0F, 1.0F, 0.0F}, {{"shape", "box"}, {"size", {1.0F, 1.0F, 1.0F}}});
    run(180);
    const nodes3d::Node3D node = nodes3d::Node3D::from(crate.getNode());
    const math::Vec3 rest = node.getWorldPosition();
    tree->shiftOrigin({128.0, 0.0, 0.0});
    EXPECT_EQ(world->getOrigin().x, 128.0);

    run(60);
    EXPECT_TRUE(math::Vec3::approximately(node.getWorldPosition(), rest - math::Vec3{128.0F, 0.0F, 0.0F}, 1e-3F));
    const std::optional<RaycastHit3D> ground = world->raycast({.origin = {22.0F, 5.0F, 3.0F}, .direction = {0.0F, -1.0F, 0.0F}, .length = 10.0F});
    ASSERT_TRUE(ground.has_value());
    EXPECT_NEAR(ground->hit.point.y, 0.0F, 1e-3F);

    bool refused = false;
    // clang-format off
    world->addStepHook(PhysicsWorld3D::StepPhase::Before, [this, &refused](float) {
        try {
            tree->shiftOrigin({64.0, 0.0, 0.0});
        } catch (const std::logic_error&) {
            refused = true;
        }
    });
    // clang-format on
    world->step(static_cast<float>(kStep));
    EXPECT_TRUE(refused);
    EXPECT_EQ(tree->getOrigin().x, 128.0);
}

} // namespace haylen::physics3d
