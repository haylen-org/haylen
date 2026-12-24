#include <gtest/gtest.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>

#include "BumperPlugin.h"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/Bodies3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Shapes3DClient.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// Plugins of every language ask and push the 3D physics worlds of the app through `haylen.physics3d.Worlds3D` and `haylen.physics3d.Bodies3D`, such as a plugin of C that makes the body of a node a bumper, over which a ball falls.
class ContractBodies3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    // Asks the world for its gravity while the backend moves the bodies, and keeps how the service answers.
    class AskingListener final : public ContactListener3D {
      public:
        AskingListener(Worlds3DClient service, HaylenHandle asked) noexcept : worlds(service), world(asked) {}

        [[nodiscard]] bool validate(const Body3D&, const Body3D&) override {
            try {
                static_cast<void>(worlds.getGravity(world));
            } catch (const core::ContractError& failure) {
                answer = failure.getResult();
            }

            return true;
        }

        std::atomic<HaylenResult> answer = HAYLEN_RESULT_OK;

      private:
        Worlds3DClient worlds;
        HaylenHandle world;
    };

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = physics().getWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
        bumper = tree->add({.position = {0.0F, 0.0F, 0.0F}});
        bumper.addComponent(physics().getBodyType(), {{"type", "static"}, {"shape", "sphere"}, {"size", {1.0F, 1.0F, 1.0F}}});
        ball = tree->add({.position = {0.0F, 2.0F, 0.0F}});
        ballBody = ball.addComponent(physics().getBodyType(), {{"shape", "sphere"}, {"size", {0.5F, 0.5F, 0.5F}}});
        bumpersObject = app.engine().findObject(core::Names::intern(TEST_BUMPERS_SERVICE));
    }

    [[nodiscard]] Physics3DPlugin& physics() {
        return app.engine().getService<Physics3DPlugin>();
    }

    [[nodiscard]] const TestBumpersTable& bumpers() const {
        return *static_cast<const TestBumpersTable*>(bumpersObject.table);
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-bumpers", .entry = &haylen_plugin_c_bumpers}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld3D> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
    nodes3d::Node3D bumper;
    nodes3d::Node3D ball;
    nodes::Component ballBody;
    HaylenObject bumpersObject{};
};

// The rays of the plugin find the node of the ball over the bumper, and the events of the step in which the ball touches the bumper reach the plugin, which throws the ball up along the normal.
TEST_F(ContractBodies3DTest, APluginSeesTheBodyOfANodeAndThrowsItWhereItTouches) {
    ASSERT_EQ(bumpers().arm(bumpersObject.self, tree->getKey(), bumper.getKey(), nullptr), HAYLEN_RESULT_OK);
    run(2);
    std::uint64_t seen = 0;
    ASSERT_EQ(bumpers().look(bumpersObject.self, &seen, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(seen, ball.getKey());

    for (int step = 0; step < 120 && bumpers().getBumps(bumpersObject.self) == 0; ++step) {
        run(1);
    }

    ASSERT_EQ(bumpers().getBumps(bumpersObject.self), 1U);
    const std::optional<Body3D> thrown = physics().findBody(ballBody);
    ASSERT_TRUE(thrown.has_value());
    EXPECT_GT(thrown->getLinearVelocity().y, 0.3F * static_cast<float>(TEST_BUMPER_SPEED));
}

// A plugin sweeps a shape of its own through the world, moves the body that it hits to another place and finds nothing where the body was.
TEST_F(ContractBodies3DTest, APluginSweepsAShapeOfItsOwnAndMovesTheBodyThatItHits) {
    run(1);
    const auto worlds = app.engine().getClient<Worlds3DClient>();
    const auto bodies = app.engine().getClient<Bodies3DClient>();
    const auto shapes = app.engine().getClient<Shapes3DClient>();
    const HaylenHandle asked = worlds.getOfTree(tree->getKey());
    const HaylenHandle probe = shapes.create(0, {.kind = Backend3DClient::ShapeKind::Sphere, .density = 1.0F, .radius = 0.25F});
    const Worlds3DClient::Hit hit = worlds.castShape(asked, probe, {.position = {-5.0F, 0.0F, 0.0F}}, {10.0F, 0.0F, 0.0F}, {.mask = ~std::uint32_t{0}});
    ASSERT_TRUE(hit.found);
    EXPECT_NEAR(hit.distance, 4.25F, 0.05F);
    EXPECT_EQ(bodies.findNode(asked, hit.body).node, bumper.getKey());

    bodies.setTransform(asked, hit.body, {.position = {0.0F, -20.0F, 0.0F}});
    EXPECT_FALSE(worlds.castShape(asked, probe, {.position = {-5.0F, 0.0F, 0.0F}}, {10.0F, 0.0F, 0.0F}, {.mask = ~std::uint32_t{0}}).found);

    // A push of a static body and the handle of a shape that the plugin released fail with the reason.
    EXPECT_THROW(bodies.applyImpulse(asked, hit.body, {0.0F, 1.0F, 0.0F}, {}), core::ContractError);
    shapes.release(probe);
    EXPECT_THROW(static_cast<void>(worlds.castShape(asked, probe, {}, {1.0F, 0.0F, 0.0F}, {})), core::ContractError);
}

// A contact filter runs while the backend moves the bodies, on the thread of the step or on a worker, and the service refuses its calls on both.
TEST_F(ContractBodies3DTest, AWorldTakesNoCallWhileItsBackendMovesTheBodies) {
    const auto worlds = app.engine().getClient<Worlds3DClient>();
    AskingListener listener(worlds, worlds.getOfTree(tree->getKey()));
    world->addContactListener(listener);
    run(60);
    world->removeContactListener(listener);
    EXPECT_NE(listener.answer, HAYLEN_RESULT_OK);
}

} // namespace haylen::physics3d
