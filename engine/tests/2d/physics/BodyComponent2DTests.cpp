#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <vector>

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/BodyEvents2D.hpp"
#include "haylen/2d/physics/CollisionFilter2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/FrameQueue.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Snapshots.hpp"
#include "haylen/core/StatePart.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentType.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "haylen/ui/input/PointerEvent.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Builds bodies from the `body2d` components of 2D nodes over a ground of the physics world of the world of the tree, with y down, and checks that their nodes follow them.
class BodyComponent2DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = nodes().createWorld();
        world = physics().createWorld(*nodesWorld, physics().getDefaultSettings());
        world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {4000.0F, 40.0F}}), .position = {0.0F, 320.0F}});
        tree = nodesWorld->getTree<nodes2d::NodeTree2D>();
    }

    [[nodiscard]] Physics2DPlugin& physics() {
        return app.engine().getService<Physics2DPlugin>();
    }

    [[nodiscard]] nodes::NodesPlugin& nodes() {
        return app.engine().getService<nodes::NodesPlugin>();
    }

    nodes::Component addBody(math::Vec2 position, const core::Json& options = core::Json::object()) {
        return tree->add({.position = position}).addComponent(physics().getBodyType(), options);
    }

    // Steps the world and plays a frame after each step, so the late phase places the nodes as the scenes of an app see them.
    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "physics2d": {"categories": ["ground", "player", "coin"]}})"}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    std::shared_ptr<nodes2d::NodeTree2D> tree;
};

// A dynamic body falls from its node onto the ground and takes its node with it, and a kinematic body follows its node.
TEST_F(BodyComponent2DTest, MovesTheNodesOfItsBodies) {
    const nodes::Component crate = addBody({0.0F, 100.0F}, {{"shape", "box"}, {"size", {32.0F, 32.0F}}});
    const nodes::Component lift = addBody({200.0F, 200.0F}, {{"type", "kinematic"}, {"shape", "circle"}});
    EXPECT_FALSE(physics().findBody(crate).has_value());

    run(180);
    const nodes2d::Node2D crateNode = nodes2d::Node2D::from(crate.getNode());
    EXPECT_NEAR(crateNode.getWorldPosition().y, 284.0F, 1.0F);
    const std::optional<Body2D> body = physics().findBody(crate);
    ASSERT_TRUE(body.has_value());
    EXPECT_NEAR(body->getPosition().y, crateNode.getWorldPosition().y, 1e-3F);

    nodes2d::Node2D liftNode = nodes2d::Node2D::from(lift.getNode());
    liftNode.setPosition({200.0F, 150.0F});
    run(3);
    const std::optional<Body2D> liftBody = physics().findBody(lift);
    ASSERT_TRUE(liftBody.has_value());
    EXPECT_NEAR(liftBody->getPosition().y, 150.0F, 0.1F);
    EXPECT_THROW(static_cast<void>(physics().findBody(tree->add({}).addComponent(nodes().getComponentTypes().find("sprite2d")))), std::invalid_argument);
}

// A `pointer2d` component with the shape `body` hears a pointer where a shape of the body of its node is, and nowhere before the body built.
TEST_F(BodyComponent2DTest, GivesItsShapeToThePointerOfItsNode) {
    const nodes::Component coin = addBody({100.0F, 50.0F}, {{"type", "static"}, {"shape", "circle"}, {"size", {40.0F, 40.0F}}});
    const graphics2d::Graphics2DPlugin& graphics = app.engine().getService<graphics2d::Graphics2DPlugin>();
    static_cast<void>(coin.getNode().addComponent(graphics.getPointerType(), {{"shape", "body"}}));
    const ui::PointerEvent press{.kind = ui::PointerEvent::Kind::Down};
    EXPECT_FALSE(graphics.point(*tree, press, {100.0F, 50.0F}));
    run(2);
    EXPECT_FALSE(graphics.point(*tree, press, {118.0F, 68.0F}));
    EXPECT_FALSE(graphics.point(*tree, press, {1.0e9F, 50.0F}));
    EXPECT_TRUE(graphics.point(*tree, press, {112.0F, 60.0F}));
}

// A display faster than the steps plays several frames between two steps, and the body arrives at its node in each step instead of passing it.
TEST_F(BodyComponent2DTest, FollowsItsNodeOnAFastDisplay) {
    const nodes::Component lift = addBody({0.0F, 0.0F}, {{"type", "kinematic"}, {"shape", "circle"}});
    nodes2d::Node2D node = nodes2d::Node2D::from(lift.getNode());
    app.frames(1, kStep);
    const std::optional<Body2D> body = physics().findBody(lift);
    ASSERT_TRUE(body.has_value());

    for (int step = 0; step < 60; ++step) {
        const float goal = node.getPosition().x;
        world->step(static_cast<float>(kStep));
        EXPECT_NEAR(body->getPosition().x, goal, 0.01F);
        for (int frame = 0; frame < 4; ++frame) {
            node.setPosition({node.getPosition().x + 0.5F, 0.0F});
            app.frames(1, kStep / 4.0);
        }
    }
}

// The body of a node that is off leaves the simulation, so nothing moves it or meets it and what rested on it falls, and it starts at rest where its node stands once the node turns on again.
TEST_F(BodyComponent2DTest, LeavesTheSimulationWhileItsNodeIsOff) {
    const nodes::Component crate = addBody({0.0F, 0.0F});
    const nodes::Component lift = addBody({200.0F, 0.0F}, {{"type", "kinematic"}});
    const nodes::Component shelf = addBody({-600.0F, 200.0F}, {{"type", "static"}});
    const nodes::Component book = addBody({-600.0F, 168.0F});
    nodes2d::Node2D shelfNode = nodes2d::Node2D::from(shelf.getNode());
    nodes2d::Node2D crateNode = nodes2d::Node2D::from(crate.getNode());
    nodes2d::Node2D liftNode = nodes2d::Node2D::from(lift.getNode());
    for (int step = 0; step < 10; ++step) {
        liftNode.setPosition({liftNode.getPosition().x + 10.0F, 0.0F});
        run(1);
    }

    EXPECT_NEAR(nodes2d::Node2D::from(book.getNode()).getWorldPosition().y, 168.0F, 1.0F);
    crateNode.setEnabled(false);
    liftNode.setEnabled(false);
    shelfNode.setEnabled(false);
    app.frames(1, kStep);
    const std::optional<Body2D> crateBody = physics().findBody(crate);
    const std::optional<Body2D> liftBody = physics().findBody(lift);
    ASSERT_TRUE(crateBody.has_value());
    ASSERT_TRUE(liftBody.has_value());
    const math::Vec2 crateRest = crateBody->getPosition();
    const math::Vec2 liftRest = liftBody->getPosition();
    run(30);
    EXPECT_EQ(crateBody->getPosition(), crateRest);
    EXPECT_EQ(liftBody->getPosition(), liftRest);
    std::vector<Body2D> found;
    world->queryPoint(crateRest, found);
    EXPECT_TRUE(found.empty());

    crateNode.setPosition({-300.0F, 50.0F});
    crateNode.setEnabled(true);
    app.frames(1, kStep);
    EXPECT_NEAR(crateBody->getPosition().x, -300.0F, 1e-3F);
    EXPECT_NEAR(crateBody->getPosition().y, 50.0F, 1e-3F);
    EXPECT_EQ(crateBody->getLinearVelocity(), math::Vec2());
    run(180);
    EXPECT_NEAR(crateNode.getWorldPosition().y, 284.0F, 1.0F);
    EXPECT_NEAR(nodes2d::Node2D::from(book.getNode()).getWorldPosition().y, 284.0F, 1.0F);
}

// A parent scaled to nothing, as an animation that lets a crate appear starts, has no place for its child, whose node takes the place of its body once the parent grows.
TEST_F(BodyComponent2DTest, PlacesItsNodeOnceItsParentGrowsFromNothing) {
    nodes2d::Node2D parent = tree->add({.position = {100.0F, 0.0F}});
    const nodes2d::Node2D child = parent.add({});
    static_cast<void>(child.addComponent(physics().getBodyType()));
    run(1);
    parent.setScale({0.0F, 0.0F});
    run(240);
    EXPECT_EQ(app.engine().getError(), nullptr);

    parent.setScale({1.0F, 1.0F});
    run(1);
    EXPECT_NEAR(child.getWorldPosition().y, 284.0F, 1.0F);
}

// An app may destroy the body that a component made, and the node of a kinematic body then moves on alone.
TEST_F(BodyComponent2DTest, KeepsRunningOnceTheAppDestroysABodyThatFollowsItsNode) {
    const nodes::Component lift = addBody({200.0F, 200.0F}, {{"type", "kinematic"}, {"shape", "circle"}});
    run(1);
    std::optional<Body2D> body = physics().findBody(lift);
    ASSERT_TRUE(body.has_value());

    body->destroy();
    run(2);
    EXPECT_EQ(app.engine().getError(), nullptr);
}

// Once every body sleeps, a run places no node and allocates nothing however many bodies the tree holds, and a change of the properties builds the body again.
TEST_F(BodyComponent2DTest, LeavesTheNodesOfSleepingBodiesAlone) {
    std::vector<nodes::Component> crates;
    for (int column = 0; column < 100; ++column) {
        crates.push_back(addBody({static_cast<float>(column) * 40.0F - 1980.0F, 284.0F}));
    }

    run(240);
    std::vector<Body2D> awake;
    world->collectAwakeBodies(awake);
    ASSERT_TRUE(awake.empty());

    nodes2d::Node2D first = nodes2d::Node2D::from(crates.front().getNode());
    first.setPosition({first.getPosition().x, 100.0F});
    {
        const test::AllocationTracker tracker;
        tree->getComponents().run(nodes::Phase::LateUpdate, static_cast<float>(kStep));
        EXPECT_EQ(tracker.getTotal(), 0U);
    }
    EXPECT_EQ(first.getWorldPosition().y, 100.0F);

    nodes::Component moved = crates.front();
    moved.set("size", core::Variant::fromVec2({64.0F, 64.0F}));
    run(1);
    const std::optional<Body2D> rebuilt = physics().findBody(moved);
    ASSERT_TRUE(rebuilt.has_value());
    EXPECT_NEAR(rebuilt->getPosition().y, 100.0F, 1.0F);
    EXPECT_THROW(moved.set("friction", core::Variant::fromNumber(std::nan(""))), std::invalid_argument);
    EXPECT_THROW(moved.set("shape", core::Variant::fromString("compound")), std::invalid_argument);
    EXPECT_THROW(moved.set("shape", core::Variant::fromString("segment")), std::invalid_argument);
}

// A place that the app gives the node of a dynamic body, asleep or in flight, takes the body there, which goes on from it, while a move of its parent leaves the body where it is.
TEST_F(BodyComponent2DTest, TeleportsTheBodyWhoseNodeTheAppPlaces) {
    nodes2d::Node2D room = tree->add({});
    const nodes::Component crate = room.add({.position = {0.0F, 280.0F}}).addComponent(physics().getBodyType(), {{"shape", "box"}, {"size", {32.0F, 32.0F}}});
    nodes2d::Node2D node = nodes2d::Node2D::from(crate.getNode());
    run(240);
    std::optional<Body2D> body = physics().findBody(crate);
    ASSERT_TRUE(body.has_value());
    ASSERT_FALSE(body->isAwake());

    node.setPosition({500.0F, 0.0F});
    app.frames(1, kStep);
    EXPECT_NEAR(body->getPosition().x, 500.0F, 0.01F);
    EXPECT_NEAR(body->getPosition().y, 0.0F, 0.01F);
    run(10);
    EXPECT_GT(node.getWorldPosition().y, 5.0F);
    EXPECT_NEAR(node.getWorldPosition().y, body->getPosition().y, 1e-3F);

    node.setX(400.0F);
    app.frames(1, kStep);
    EXPECT_NEAR(body->getPosition().x, 400.0F, 0.01F);
    node.setY(20.0F);
    app.frames(1, kStep);
    EXPECT_NEAR(body->getPosition().y, 20.0F, 0.01F);

    const float speed = body->getLinearVelocity().y;
    ASSERT_GT(speed, 50.0F);
    node.setWorldPosition({-300.0F, -100.0F});
    app.frames(1, kStep);
    EXPECT_NEAR(body->getPosition().x, -300.0F, 0.01F);
    EXPECT_NEAR(body->getLinearVelocity().y, speed, 0.01F);

    run(240);
    ASSERT_FALSE(body->isAwake());
    const float rest = body->getPosition().x;
    room.setPosition({50.0F, 0.0F});
    app.frames(2, kStep);
    EXPECT_NEAR(body->getPosition().x, rest, 0.01F);
}

// The place that a body gives its node never comes back to the body, however the parent turns and scales it and wherever between two steps the node shows it, so a world whose nodes are drawn steps to the same state as one whose nodes nobody reads.
TEST_F(BodyComponent2DTest, NeverMovesABodyByThePlaceThatItGaveItsNode) {
    // clang-format off
    const auto fall = [this](bool drawn) {
        const std::shared_ptr<nodes::World> scene = nodes().createWorld();
        const std::shared_ptr<PhysicsWorld2D> falling = physics().createWorld(*scene, {.interpolate = true});
        falling->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {4000.0F, 40.0F}}), .position = {0.0F, 320.0F}});
        nodes2d::Node2D room = scene->getTree<nodes2d::NodeTree2D>()->add({.position = {13.0F, -7.0F}, .rotation = 0.7F, .scale = {3.0F, 3.0F}});
        const nodes::Component crate = room.add({.position = {5.0F, 11.0F}, .rotation = 0.3F}).addComponent(physics().getBodyType(), {{"shape", "box"}, {"size", {32.0F, 32.0F}}});
        app.frames(1, kStep);
        Body2D body = physics().findBody(crate).value();
        body.setAngularVelocity(5.0F);

        std::vector<std::uint64_t> hashes;
        for (int step = 0; step < 180; ++step) {
            falling->step(static_cast<float>(kStep));
            hashes.push_back(falling->computeStateHash());
            if (drawn) {
                app.frames(3, kStep * 0.3);
            }
        }

        return hashes;
    };
    // clang-format on

    EXPECT_EQ(fall(true), fall(false));
}

// A match that rolls back plays the steps of a respawn again, which places the node of the body in its step, and reaches the state of a match that heard of it in time.
TEST_F(BodyComponent2DTest, PlaysARespawnByItsNodeAgainToTheSameSteps) {
    struct Match {
        std::shared_ptr<nodes::World> scene{};
        std::shared_ptr<PhysicsWorld2D> physics{};
        std::shared_ptr<nodes2d::NodeTree2D> tree{};
        nodes2d::Node2D hero{};
    };

    // clang-format off
    const auto start = [this] {
        Match match{.scene = nodes().createWorld()};
        match.physics = physics().createWorld(*match.scene, {.interpolate = true});
        match.physics->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {4000.0F, 40.0F}}), .position = {0.0F, 320.0F}});
        match.tree = match.scene->getTree<nodes2d::NodeTree2D>();
        match.hero = match.tree->add({});
        const nodes::Component component = match.hero.addComponent(physics().getBodyType(), {{"shape", "box"}, {"size", {32.0F, 32.0F}}});
        app.frames(1, kStep);
        physics().findBody(component).value().setAngularVelocity(5.0F);
        return match;
    };
    // clang-format on

    constexpr std::uint64_t kRespawnStep = 20;
    constexpr std::uint64_t kArrivalStep = 23;
    constexpr std::uint64_t kLastStep = 60;
    // clang-format off
    const auto play = [](const Match& match, std::uint64_t step, bool knows) {
        if (knows && step == kRespawnStep) {
            nodes2d::Node2D hero = match.hero;
            hero.setPosition({200.0F, -100.0F});
        }

        match.physics->step(static_cast<float>(kStep));
        return match.physics->computeStateHash();
    };
    // clang-format on

    const Match timely = start();
    std::vector<std::uint64_t> expected;
    for (std::uint64_t step = 0; step < kLastStep; ++step) {
        expected.push_back(play(timely, step, true));
        app.frames(1, kStep * 0.7);
    }

    const Match late = start();
    core::TypeRegistry types;
    types.add<core::Snapshots::ResimulationChanged>();
    core::FrameQueue queue;
    core::EventBus events(types, queue);
    core::Snapshots snapshots(events);
    core::StatePart<PhysicsWorld2D> bodies(*late.physics);
    core::StatePart<nodes::NodeTree> nodesOfMatch(*late.tree);
    snapshots.add("physics2d", bodies.getClient());
    snapshots.add("nodes2d", nodesOfMatch.getClient());
    for (std::uint64_t step = 0; step < kArrivalStep; ++step) {
        snapshots.save(step);
        static_cast<void>(play(late, step, false));
        app.frames(1, kStep * 0.7);
    }

    snapshots.restore(kRespawnStep);
    for (std::uint64_t step = kRespawnStep; step < kLastStep; ++step) {
        snapshots.save(step);
        EXPECT_EQ(play(late, step, true), expected[step]) << "Step " << step << ".";
        if (step >= kArrivalStep) {
            app.frames(1, kStep * 0.7);
        }
    }
}

// A kinematic body that syncs its node carries the node as its velocity moves it, a dynamic body that syncs to its node follows the node through its velocities, and a static body keeps the sync of its type.
TEST_F(BodyComponent2DTest, SyncsTheWayItsPropertyChooses) {
    const nodes::Component cart = addBody({0.0F, 100.0F}, {{"type", "kinematic"}, {"sync", "body"}});
    const nodes::Component held = addBody({300.0F, 100.0F}, {{"sync", "node"}, {"gravityScale", 0.0F}});
    run(1);

    const std::optional<Body2D> cartBody = physics().findBody(cart);
    ASSERT_TRUE(cartBody.has_value());
    Body2D moving = *cartBody;
    moving.setLinearVelocity({60.0F, 0.0F});
    run(60);
    EXPECT_NEAR(nodes2d::Node2D::from(cart.getNode()).getWorldPosition().x, 60.0F, 2.0F);

    nodes2d::Node2D hand = nodes2d::Node2D::from(held.getNode());
    hand.setPosition({300.0F, 50.0F});
    run(3);
    const std::optional<Body2D> heldBody = physics().findBody(held);
    ASSERT_TRUE(heldBody.has_value());
    EXPECT_NEAR(heldBody->getPosition().y, 50.0F, 1.0F);
    EXPECT_EQ(hand.getWorldPosition().y, 50.0F);

    nodes::Component ground = addBody({0.0F, -500.0F}, {{"type", "static"}});
    EXPECT_THROW(ground.set("sync", core::Variant::fromString("node")), std::invalid_argument);
}

// The shape, the material, the filter by the names of the categories of the app, the sensor flag and the events reach the body, and a category that the app does not name is refused.
TEST_F(BodyComponent2DTest, BuildsTheBodyThatItsPropertiesDescribe) {
    const nodes::Component coin = addBody({0.0F, 0.0F}, {{"type", "static"}, {"shape", "polygon"}, {"points", {{-8.0F, 8.0F}, {8.0F, 8.0F}, {0.0F, -8.0F}}}, {"category", core::Json::array({"coin"})}, {"mask", core::Json::array({"player"})}, {"sensor", true}, {"friction", 0.1F}, {"hitEvents", false}});
    run(1);

    const std::optional<Body2D> body = physics().findBody(coin);
    ASSERT_TRUE(body.has_value());
    const std::shared_ptr<const CollisionShape2D> shape = body->getShape();
    ASSERT_NE(shape, nullptr);
    EXPECT_EQ(shape->getKind(), CollisionShape2D::Kind::Polygon);
    const CollisionFilter2D filter = body->getFilter();
    EXPECT_EQ(filter.category, std::uint32_t{4});
    EXPECT_EQ(filter.mask, std::uint32_t{2});
    EXPECT_TRUE(body->isSensor());
    EXPECT_FLOAT_EQ(body->getMaterial().friction, 0.1F);
    EXPECT_FALSE(body->getEvents().hit);
    EXPECT_THROW(addBody({0.0F, 0.0F}, {{"category", core::Json::array({"enemy"})}}), std::invalid_argument);
}

// A body component hears the contacts and the sensors of its body from its own side with the node of the other body, a body that no component built has no node, and a slot that removes a node of the step leaves the other slots their events.
TEST_F(BodyComponent2DTest, TellsWhatItsBodyMeets) {
    using Kind = BodyEvents2D::Kind;
    const nodes::Component plate = addBody({0.0F, 200.0F}, {{"type", "static"}, {"shape", "box"}, {"size", {128.0F, 32.0F}}});
    const nodes::Component crate = addBody({0.0F, 160.0F}, {{"shape", "box"}, {"size", {32.0F, 32.0F}}});
    const nodes::Component zone = addBody({0.0F, 176.0F}, {{"type", "static"}, {"shape", "box"}, {"size", {128.0F, 8.0F}}, {"sensor", true}});
    const nodes::Component loose = addBody({400.0F, 280.0F});
    nodes2d::Node2D plateNode = nodes2d::Node2D::from(plate.getNode());
    std::vector<BodyEvents2D::Event> crateMeets;
    std::vector<BodyEvents2D::Event> plateMeets;
    std::vector<BodyEvents2D::Event> looseMeets;
    std::vector<nodes2d::Node2D> visitors;
    // clang-format off
    BodyEvents2D(crate).onEvent(Kind::ContactBegin, [&crateMeets, &plateNode](const BodyEvents2D::Event& event) {
        crateMeets.push_back(event);
        plateNode.destroy();
    });
    BodyEvents2D(plate).onEvent(Kind::ContactBegin, [&plateMeets](const BodyEvents2D::Event& event) {
        plateMeets.push_back(event);
    });
    BodyEvents2D(loose).onEvent(Kind::ContactBegin, [&looseMeets](const BodyEvents2D::Event& event) {
        looseMeets.push_back(event);
    });
    BodyEvents2D(zone).onEvent(Kind::SensorBegin, [&visitors](const BodyEvents2D::Event& event) {
        visitors.push_back(event.node);
    });
    // clang-format on

    for (int step = 0; step < 60 && crateMeets.empty(); ++step) {
        run(1);
    }

    ASSERT_EQ(crateMeets.size(), 1U);
    ASSERT_EQ(plateMeets.size(), 1U);
    EXPECT_EQ(plateMeets.front().node, crate.getNode());
    EXPECT_GT(crateMeets.front().contact.normal.y, 0.9F);
    EXPECT_LT(plateMeets.front().contact.normal.y, -0.9F);
    ASSERT_EQ(looseMeets.size(), 1U);
    EXPECT_FALSE(looseMeets.front().node.isValid());
    ASSERT_EQ(visitors.size(), 1U);
    EXPECT_EQ(visitors.front(), crate.getNode());
    EXPECT_THROW(BodyEvents2D(tree->add({}).addComponent(nodes().getComponentTypes().find("sprite2d"))), std::invalid_argument);
}

} // namespace haylen::physics2d
