#include <gtest/gtest.h>

#include <functional>
#include <limits>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/audio/Audio.hpp"
#include "haylen/audio/Listener.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FrameClock.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"
#include "support/VectorExpectations.hpp"

namespace haylen::nodes2d {

class NodeTree2DTest : public ::testing::Test {};

TEST_F(NodeTree2DTest, ComposesNestedTransformsLikeTheirProduct) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D tank = tree->add({.name = "tank", .position = {100.0F, 50.0F}, .rotation = 0.5F, .scale = {2.0F, 1.5F}});
    Node2D turret = tank.add({.name = "turret", .position = {10.0F, -4.0F}, .rotation = -0.25F, .scale = {0.5F, 0.5F}});
    const Node2D barrel = turret.add({.name = "barrel", .position = {8.0F, 0.0F}, .rotation = 0.1F});

    const math::Transform2D expected = math::Transform2D::compose({100.0F, 50.0F}, 0.5F, {2.0F, 1.5F}) * math::Transform2D::compose({10.0F, -4.0F}, -0.25F, {0.5F, 0.5F}) * math::Transform2D::compose({8.0F, 0.0F}, 0.1F, {1.0F, 1.0F});
    test::VectorExpectations::expectNear(barrel.toWorld({3.0F, 2.0F}), expected.apply({3.0F, 2.0F}));
    test::VectorExpectations::expectNear(barrel.toLocal(expected.apply({3.0F, 2.0F})), {3.0F, 2.0F});
    EXPECT_EQ(barrel.getPath(), "tank/turret/barrel");
    EXPECT_EQ(tree->find("tank/turret/barrel"), barrel);
    EXPECT_EQ(tank.find("turret"), turret);

    // Moving the root moves every descendant, and the local state of the children stays.
    tank.setPosition({0.0F, 0.0F});
    tank.setRotation(0.0F);
    tank.setScale({1.0F, 1.0F});
    const math::Transform2D moved = math::Transform2D::compose({10.0F, -4.0F}, -0.25F, {0.5F, 0.5F}) * math::Transform2D::compose({8.0F, 0.0F}, 0.1F, {1.0F, 1.0F});
    test::VectorExpectations::expectNear(barrel.toWorld({}), moved.apply({}));
    test::VectorExpectations::expectNear(turret.getPosition(), {10.0F, -4.0F});
}

TEST_F(NodeTree2DTest, InheritsColorsVisibilityAndLayers) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D root = tree->add({.color = {1.0F, 0.5F, 1.0F, 0.5F}, .layer = 2});
    const Node2D child = root.add({.color = {0.5F, 1.0F, 1.0F, 1.0F}, .layer = 3});
    EXPECT_EQ(child.getWorldColor(), (math::Color{0.5F, 0.5F, 1.0F, 0.5F}));
    EXPECT_EQ(child.getWorldLayer(), 5);
    EXPECT_TRUE(child.isWorldVisible());

    root.setVisible(false);
    EXPECT_FALSE(child.isWorldVisible());
    EXPECT_TRUE(child.isVisible());

    root.setVisible(true);
    root.setEnabled(false);
    EXPECT_FALSE(child.isWorldVisible());
}

TEST_F(NodeTree2DTest, KeepsItsPlaceInTheWorldUnderANewParentWhenAsked) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    const Node2D parent = tree->add({.position = {100.0F, 0.0F}, .rotation = 1.0F, .scale = {2.0F, 2.0F}});
    Node2D node = tree->add({.position = {30.0F, 40.0F}, .rotation = 0.25F});
    node.setParent(parent, true);
    test::VectorExpectations::expectNear(node.getWorldPosition(), {30.0F, 40.0F});
    EXPECT_NEAR(node.getWorldRotation(), 0.25F, 1e-5F);
    test::VectorExpectations::expectNear(node.getWorldScale(), {1.0F, 1.0F});

    node.setWorldPosition({-5.0F, 7.0F});
    test::VectorExpectations::expectNear(node.toWorld({}), {-5.0F, 7.0F});

    const Node2D flat = tree->add({.scale = {0.0F, 0.0F}});
    EXPECT_THROW(node.setParent(flat, true), std::invalid_argument);
    EXPECT_EQ(node.getParent(), parent);
}

TEST_F(NodeTree2DTest, OnlyMovesANodeToTheEndUnderTheParentThatItHas) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    const Node2D hand = tree->add({.name = "hand"});
    Node2D first = hand.add({.name = "first"});
    const Node2D second = hand.add({.name = "second"});
    int heard = 0;
    for (const nodes::NodeEvent event : {nodes::NodeEvent::ParentChanged, nodes::NodeEvent::ChildAdded, nodes::NodeEvent::ChildRemoved}) {
        static_cast<void>(hand.on(event, [&heard](const nodes::Node&) { ++heard; }));
        static_cast<void>(first.on(event, [&heard](const nodes::Node&) { ++heard; }));
    }

    first.setParent(hand);
    EXPECT_EQ(hand.getChildren(), (std::vector<Node2D>{second, first}));
    EXPECT_EQ(heard, 0);
}

// A character that faces left through a negative scale stays upright however its place in the world changes, so the app turns it back with its scale alone.
TEST_F(NodeTree2DTest, KeepsAMirroredNodeUprightThroughItsWorldState) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    const Node2D ship = tree->add({.position = {100.0F, 0.0F}, .rotation = 0.5F, .scale = {2.0F, 1.0F}});
    Node2D hero = ship.add({.rotation = 0.75F, .scale = {-1.0F, 1.0F}});
    hero.setWorldPosition({40.0F, 30.0F});
    test::VectorExpectations::expectNear(hero.getWorldPosition(), {40.0F, 30.0F});
    EXPECT_FLOAT_EQ(hero.getRotation(), 0.75F);
    EXPECT_EQ(hero.getScale(), (math::Vec2{-1.0F, 1.0F}));

    hero.setWorldRotation(1.0F);
    EXPECT_NEAR(hero.getWorldRotation(), 1.0F, 1.0e-5F);
    EXPECT_EQ(hero.getScale(), (math::Vec2{-1.0F, 1.0F}));

    Node2D pilot = tree->add({.scale = {-1.0F, 1.0F}});
    pilot.setParent(tree->add({.position = {10.0F, 0.0F}}), true);
    EXPECT_NEAR(pilot.getRotation(), 0.0F, 1.0e-5F);
    test::VectorExpectations::expectNear(pilot.getScale(), {-1.0F, 1.0F});
}

// A node that a step mirrors draws at its full width in every frame between the steps.
TEST_F(NodeTree2DTest, MirrorsANodeBetweenTheStepsAtOnce) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D hero = tree->add({.interpolate = true});
    tree->beginStep();
    hero.setPosition({10.0F, 0.0F});
    hero.setScaleX(-1.0F);
    tree->blendSteps(0.5F);
    const math::Transform2D shown = hero.getWorldTransform();
    EXPECT_FLOAT_EQ(shown.tx, 5.0F);
    EXPECT_FLOAT_EQ(shown.a, -1.0F);
}

TEST_F(NodeTree2DTest, DestroysChainsDeeperThanTheStackHolds) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D root = tree->add({.name = "root"});
    Node2D last = root;
    for (int level = 0; level < 300000; ++level) {
        last = last.add({});
    }

    std::size_t gone = 0;
    tree->destroyed.connect([&gone](const nodes::Node&) { ++gone; });
    root.destroy();

    EXPECT_EQ(gone, 300001U);
    EXPECT_FALSE(last.isValid());
    EXPECT_EQ(tree->size(), 0U);
}

// A spawner puts a new enemy in the place of each one that goes, and an explosion follows every node that goes, which would never end if the nodes that go with the spawner or the tree called for more.
TEST_F(NodeTree2DTest, TakesTheNodesThatListenersAddToNodesOnTheirWayOut) {
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D spawner = tree->add({.name = "spawner"});
    Node2D enemy = spawner.add({.name = "enemy"});
    int spawned = 0;
    // clang-format off
    static_cast<void>(spawner.on(nodes::NodeEvent::ChildRemoved, [&spawner, &spawned](const nodes::Node&) {
        ASSERT_LT(++spawned, 10);
        spawner.add({.name = "enemy"});
    }));
    // clang-format on
    enemy.destroy();
    EXPECT_EQ(spawner.getChildCount(), 1U);
    spawner.destroy();
    EXPECT_EQ(spawned, 2);
    EXPECT_EQ(tree->size(), 0U);

    nodes::NodeTree::State empty;
    tree->save(empty);
    int explosions = 0;
    // clang-format off
    tree->destroyed.connect([&tree, &explosions](const nodes::Node&) {
        ASSERT_LT(++explosions, 10);
        tree->add({.name = "explosion"});
    });
    // clang-format on
    tree->add({.name = "crate"});
    tree->clear();
    EXPECT_EQ(explosions, 1);
    EXPECT_EQ(tree->size(), 0U);

    tree->add({.name = "crate"});
    tree->restore(empty);
    EXPECT_EQ(explosions, 2);
    EXPECT_EQ(tree->size(), 0U);
}

TEST_F(NodeTree2DTest, MovesManyNodesFromBuffersAndUpdatesLargeTreesInParallel) {
    test::EngineFixture fixture;
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    std::vector<Node2D> nodes;
    for (int index = 0; index < 6000; ++index) {
        const Node2D root = tree->add({.position = {static_cast<float>(index), 0.0F}});
        nodes.push_back(root.add({.position = {0.0F, 1.0F}}));
    }

    std::vector<float> values(nodes.size() * NodeTree2D::kTransformFloats);
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        values[index * 3] = 2.0F;
        values[index * 3 + 1] = 3.0F;
    }

    tree->writeTransforms(nodes, values);
    tree->update(&fixture.engine().getJobs());

    std::vector<float> world(nodes.size() * NodeTree2D::kTransformFloats);
    tree->readWorldTransforms(nodes, world);
    EXPECT_FLOAT_EQ(world[0], 2.0F);
    EXPECT_FLOAT_EQ(world[(nodes.size() - 1) * 3], 5999.0F + 2.0F);
    EXPECT_FLOAT_EQ(world[(nodes.size() - 1) * 3 + 1], 3.0F);
    EXPECT_THROW(tree->writeTransforms(nodes, std::span<const float>(values).first(3)), std::invalid_argument);
}

// Every way into a node refuses a value that no node can hold where it is written, with the node, the property and the value, and changes nothing.
TEST_F(NodeTree2DTest, RefusesAValueThatNoNodeHoldsWhereItIsWritten) {
    constexpr float kNothing = std::numeric_limits<float>::quiet_NaN();
    constexpr float kEndless = std::numeric_limits<float>::infinity();
    const std::shared_ptr<NodeTree2D> tree = NodeTree2D::create();
    Node2D tank = tree->add({.name = "tank", .position = {1.0F, 2.0F}, .scale = {1e-6F, 1e-6F}});
    Node2D gun = tank.add({.name = "gun", .position = {4.0F, 5.0F}});
    Node2D tip = tree->add({.name = "speck", .scale = {1e-20F, 1e-20F}}).add({.name = "tip"});

    struct Refusal {
        std::function<void()> call;
        std::string sentence;
    };
    // clang-format off
    const std::vector<Refusal> refusals{
        {[&] { gun.setPosition({kNothing, 1.5F}); }, "The property \"position\" of the node \"tank/gun\" takes finite numbers, while it was given (nan, 1.5)."},
        {[&] { gun.setX(kEndless); }, "The property \"x\" of the node \"tank/gun\" takes a finite number, while it was given inf."},
        {[&] { gun.setY(kNothing); }, "The property \"y\" of the node \"tank/gun\" takes a finite number, while it was given nan."},
        {[&] { gun.setRotation(kNothing); }, "The property \"rotation\" of the node \"tank/gun\" takes a finite number, while it was given nan."},
        {[&] { gun.setScale({1.0F, kEndless}); }, "The property \"scale\" of the node \"tank/gun\" takes finite numbers, while it was given (1, inf)."},
        {[&] { gun.setScaleX(kNothing); }, "The property \"scaleX\" of the node \"tank/gun\" takes a finite number, while it was given nan."},
        {[&] { gun.setScaleY(kNothing); }, "The property \"scaleY\" of the node \"tank/gun\" takes a finite number, while it was given nan."},
        {[&] { gun.setColor({.r = 1.0F, .g = kNothing, .b = 0.0F, .a = 1.0F}); }, "The property \"color\" of the node \"tank/gun\" takes a color of finite numbers, while it was given (1, nan, 0, 1)."},
        {[&] { gun.setDepth(kNothing); }, "The property \"depth\" of the node \"tank/gun\" takes a finite number, while it was given nan."},
        {[&] { gun.setSortOffset(kNothing); }, "The property \"sortOffset\" of the node \"tank/gun\" takes a finite number, while it was given nan."},
        {[&] { gun.setWorldPosition({0.0F, kNothing}); }, "The property \"worldPosition\" of the node \"tank/gun\" takes finite numbers, while it was given (0, nan)."},
        {[&] { gun.setWorldPosition({1e38F, 2.0F}); }, "The property \"position\" of the node \"tank/gun\" takes finite numbers, while it was given (inf, 0)."},
        {[&] { gun.setWorldRotation(kEndless); }, "The property \"worldRotation\" of the node \"tank/gun\" takes a finite number, while it was given inf."},
        {[&] { tip.setWorldRotation(1.0F); }, "The property \"rotation\" of the node \"speck/tip\" takes a finite number, while it was given nan."},
        {[&] { static_cast<void>(tank.add({.name = "hatch", .scale = {1.0F, kNothing}})); }, "The property \"scaleY\" of the node \"tank/hatch\" takes a finite number, while it was given nan."},
        {[&] { tree->writeTransforms(std::vector{tank, gun}, std::vector{9.0F, 9.0F, 0.0F, 9.0F, kNothing, 0.0F}); }, "The property \"position\" of the node \"tank/gun\" takes finite numbers, while it was given (9, nan)."},
    };
    // clang-format on
    for (const Refusal& refusal : refusals) {
        try {
            refusal.call();
            ADD_FAILURE() << "Nothing refused this: " << refusal.sentence;
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string(error.what()), refusal.sentence);
        }
    }

    EXPECT_EQ(gun.getPosition(), (math::Vec2{4.0F, 5.0F}));
    EXPECT_EQ(gun.getScale(), (math::Vec2{1.0F, 1.0F}));
    EXPECT_EQ(tank.getPosition(), (math::Vec2{1.0F, 2.0F}));
    EXPECT_EQ(tank.getChildCount(), 1U);
}

// The listener follows the first node that holds one, faces into the plane with its right along the node, and measures its velocity from the motion of the node over the frame.
TEST_F(NodeTree2DTest, PlacesTheListenerOfTheAudioAtItsNode) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    nodes::NodesPlugin& plugin = engine.getService<nodes::NodesPlugin>();
    const std::shared_ptr<nodes::World> world = plugin.createWorld();
    const std::shared_ptr<NodeTree2D> tree = world->getTree<NodeTree2D>();
    const Node2D parent = tree->add({.position = {100.0F, 0.0F}, .rotation = 1.5707964F});
    Node2D ear = parent.add({.position = {10.0F, 0.0F}, .rotation = -1.5707964F});
    static_cast<void>(ear.addComponent(plugin.getComponentTypes().find("listener2d")));
    fixture.frames(1);

    const audio::Listener& placed = engine.getService<audio::Audio>().getMixer().getListener();
    test::VectorExpectations::expectNear(math::Vec2{placed.position.x, placed.position.y}, {100.0F, 10.0F});
    EXPECT_FLOAT_EQ(placed.position.z, 0.0F);
    test::VectorExpectations::expectNear(math::Vec2{placed.up.x, placed.up.y}, {0.0F, 1.0F});

    ear.setX(20.0F);
    fixture.frames(1);
    const auto seconds = static_cast<float>(engine.getClock().getDelta());
    const audio::Listener& moving = engine.getService<audio::Audio>().getMixer().getListener();
    test::VectorExpectations::expectNear(math::Vec2{moving.position.x, moving.position.y}, {100.0F, 20.0F});
    test::VectorExpectations::expectNear(math::Vec2{moving.velocity.x, moving.velocity.y}, {0.0F, 10.0F / seconds});

    // A mirrored node keeps the left and the right of the player.
    ear.setScaleX(-1.0F);
    fixture.frames(1);
    const audio::Listener& mirrored = engine.getService<audio::Audio>().getMixer().getListener();
    test::VectorExpectations::expectNear(math::Vec2{mirrored.up.x, mirrored.up.y}, {0.0F, 1.0F});
}

} // namespace haylen::nodes2d
