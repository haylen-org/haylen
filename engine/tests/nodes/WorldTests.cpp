#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <stdexcept>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneLoad.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeEvent.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::nodes {

// A scene owns its world from the start of its load until it unloads, with the trees of its nodes and the physics worlds that the plugins keep in it.
class WorldTest : public ::testing::Test {
  protected:
    // A scene that fills its world as it loads: a 2D physics world, a 3D physics world and a node of the 2D tree with a body, which builds in the 2D physics world of the world.
    class FilledScene final : public core::Scene {
      public:
        void load(core::Engine& engine, core::SceneLoad&) override {
            World& filled = *getWorld();
            physics2d::Physics2DPlugin& physics = engine.getService<physics2d::Physics2DPlugin>();
            world2d = physics.getWorld(filled);
            world3d = engine.getService<physics3d::Physics3DPlugin>().getWorld(filled);
            node = filled.getTree<nodes2d::NodeTree2D>()->add({});
            body = node->addComponent(physics.getBodyType());
        }

        std::shared_ptr<physics2d::PhysicsWorld2D> world2d;
        std::shared_ptr<physics3d::PhysicsWorld3D> world3d;
        std::optional<nodes2d::Node2D> node;
        std::optional<Component> body;
    };

    [[nodiscard]] core::SceneManager& scenes() {
        return fixture.engine().getService<core::SceneManager>();
    }

    [[nodiscard]] physics2d::Physics2DPlugin& physics() {
        return fixture.engine().getService<physics2d::Physics2DPlugin>();
    }

    test::EngineFixture fixture;
};

TEST_F(WorldTest, LoadsEntersPausesExitsAndUnloadsWithItsScene) {
    const auto scene = std::make_shared<FilledScene>();
    EXPECT_THROW(static_cast<void>(scene->getWorld()), std::logic_error);

    scenes().push(scene);
    fixture.frames(2);
    ASSERT_EQ(scene->getState(), core::Scene::State::Active);
    const std::shared_ptr<World> world = scene->getWorld();
    ASSERT_NE(world, nullptr);
    EXPECT_FALSE(world->isPaused());
    EXPECT_EQ(physics().findWorld(*world), scene->world2d);
    ASSERT_TRUE(physics().findBody(*scene->body).has_value());
    EXPECT_EQ(scene->world2d->getStats().bodies, 1);

    // A scene that covers it pauses its world, which runs again once the scene on top leaves.
    const auto cover = std::make_shared<FilledScene>();
    scenes().push(cover);
    fixture.frames(2);
    EXPECT_TRUE(world->isPaused());
    EXPECT_FALSE(cover->getWorld()->isPaused());
    scenes().pop();
    fixture.frames(2);
    EXPECT_FALSE(world->isPaused());
    EXPECT_TRUE(cover->world2d->isDestroyed());

    // Once the scene unloaded, its world is destroyed with its nodes and its physics worlds, and the scene holds no world until it loads again.
    scenes().pop();
    fixture.frames(2);
    EXPECT_EQ(scene->getState(), core::Scene::State::Unloaded);
    EXPECT_TRUE(world->isDestroyed());
    EXPECT_EQ(world->findTree(Dimension::TwoD), nullptr);
    EXPECT_FALSE(scene->node->isValid());
    EXPECT_TRUE(scene->world2d->isDestroyed());
    EXPECT_TRUE(scene->world3d->isDestroyed());
    EXPECT_EQ(physics().findWorld(*world), nullptr);
    EXPECT_THROW(static_cast<void>(scene->getWorld()), std::logic_error);
    EXPECT_THROW(static_cast<void>(world->getTree(Dimension::ThreeD)), std::logic_error);
}

TEST_F(WorldTest, KeepsTheWorldsOfStackedScenesApart) {
    const auto below = std::make_shared<FilledScene>();
    scenes().push(below);
    fixture.frames(2);
    const auto above = std::make_shared<FilledScene>();
    scenes().push(above);
    fixture.frames(2);

    ASSERT_NE(below->getWorld(), above->getWorld());
    EXPECT_NE(below->world2d, above->world2d);
    EXPECT_NE(below->world3d, above->world3d);
    EXPECT_EQ(below->world2d->getStats().bodies, 1);
    EXPECT_EQ(above->world2d->getStats().bodies, 1);
    ASSERT_TRUE(physics().findBody(*above->body).has_value());

    // The scene above takes its physics worlds along as it unloads, and the scene below keeps its own.
    scenes().pop();
    fixture.frames(2);
    EXPECT_TRUE(above->world2d->isDestroyed());
    EXPECT_TRUE(above->world3d->isDestroyed());
    EXPECT_FALSE(below->world2d->isDestroyed());
    EXPECT_FALSE(below->world3d->isDestroyed());
    EXPECT_EQ(below->world2d->getStats().bodies, 1);
    EXPECT_TRUE(physics().findBody(*below->body).has_value());
}

// A world that its owner makes holds its trees and its parts until it is destroyed, and a part that another part replaces ends at once.
TEST_F(WorldTest, EndsItsPartsAndTreesWhenDestroyed) {
    const std::shared_ptr<World> world = fixture.engine().getService<NodesPlugin>().createWorld();
    const std::shared_ptr<physics2d::PhysicsWorld2D> first = physics().getWorld(*world);
    EXPECT_EQ(physics().getWorld(*world), first);

    const std::shared_ptr<physics2d::PhysicsWorld2D> second = physics().createWorld(*world, physics().getDefaultSettings());
    EXPECT_TRUE(first->isDestroyed());
    EXPECT_EQ(physics().findWorld(*world), second);

    const nodes2d::Node2D node = world->getTree<nodes2d::NodeTree2D>()->add({});
    world->destroy();
    EXPECT_TRUE(second->isDestroyed());
    EXPECT_FALSE(node.isValid());
    EXPECT_THROW(static_cast<void>(physics().getWorld(*world)), std::logic_error);
}

// A listener that fails keeps no node of a world that goes, such as one whose sound would play on, and its failure still reaches the caller.
TEST_F(WorldTest, DestroysEveryNodeWhenAListenerFails) {
    const std::shared_ptr<World> world = fixture.engine().getService<NodesPlugin>().createWorld();
    const std::shared_ptr<nodes2d::NodeTree2D> tree = world->getTree<nodes2d::NodeTree2D>();
    const nodes2d::Node2D crate = tree->add({.name = "crate"});
    const nodes2d::Node2D lamp = tree->add({.name = "lamp"});
    static_cast<void>(crate.on(NodeEvent::Destroyed, [](const Node&) { throw std::runtime_error("The crate is stuck."); }));

    EXPECT_THROW(world->destroy(), std::runtime_error);
    EXPECT_FALSE(crate.isValid());
    EXPECT_FALSE(lamp.isValid());
    EXPECT_EQ(tree->size(), 0U);
}

} // namespace haylen::nodes
