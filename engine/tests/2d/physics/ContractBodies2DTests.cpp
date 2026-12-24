#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>

#include "HoverPlugin.h"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Bodies2DClient.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Shapes2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Plugins of every language ask and push the 2D physics worlds of the app through `haylen.physics2d.Worlds2D` and `haylen.physics2d.Bodies2D`, such as a plugin of C that holds the body of a node in the air, over a ground whose top is at 300 with y down.
class ContractBodies2DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    // Asks the world for its gravity while the backend moves the bodies, and keeps how the service answers.
    class AskingListener final : public ContactListener2D {
      public:
        AskingListener(Worlds2DClient service, HaylenHandle asked) noexcept : worlds(service), world(asked) {}

        [[nodiscard]] bool validate(const Body2D&, const Body2D&) override {
            try {
                static_cast<void>(worlds.getGravity(world));
            } catch (const core::ContractError& failure) {
                answer = failure.getResult();
            }

            return true;
        }

        HaylenResult answer = HAYLEN_RESULT_OK;

      private:
        Worlds2DClient worlds;
        HaylenHandle world;
    };

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = physics().getWorld(*nodesWorld);
        ground = world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {4000.0F, 40.0F}}), .position = {0.0F, 320.0F}});
        crate = nodesWorld->getTree<nodes2d::NodeTree2D>()->add({.position = {0.0F, 200.0F}});
        body = crate.addComponent(physics().getBodyType(), {{"size", {32.0F, 32.0F}}});
        hoverObject = app.engine().findObject(core::Names::intern(TEST_HOVER_SERVICE));
    }

    [[nodiscard]] Physics2DPlugin& physics() {
        return app.engine().getService<Physics2DPlugin>();
    }

    [[nodiscard]] const TestHoverTable& hover() const {
        return *static_cast<const TestHoverTable*>(hoverObject.table);
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-hover", .entry = &haylen_plugin_c_hover}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    Body2D ground;
    nodes2d::Node2D crate;
    nodes::Component body;
    HaylenObject hoverObject{};
};

// The step hook of the plugin casts its rays and holds the crate at its height. Once the hook leaves, the crate falls, and the events of the step in which it lands reach the plugin, which throws it up again.
TEST_F(ContractBodies2DTest, APluginHoldsTheBodyOfANodeInTheAirAndThrowsItUpWhereItLands) {
    ASSERT_EQ(hover().lift(hoverObject.self, crate.getTree().getKey(), crate.getKey(), nullptr), HAYLEN_RESULT_OK);
    run(240);
    EXPECT_NEAR(crate.getWorldPosition().y, 300.0F - static_cast<float>(TEST_HOVER_HEIGHT), 1.0F);
    EXPECT_EQ(hover().getGround(hoverObject.self), ground.getId());
    EXPECT_EQ(hover().getLandings(hoverObject.self), 0U);

    ASSERT_EQ(hover().drop(hoverObject.self, nullptr), HAYLEN_RESULT_OK);
    for (int step = 0; step < 120 && hover().getLandings(hoverObject.self) == 0; ++step) {
        run(1);
    }

    ASSERT_EQ(hover().getLandings(hoverObject.self), 1U);
    const std::optional<Body2D> thrown = physics().findBody(body);
    ASSERT_TRUE(thrown.has_value());
    EXPECT_LT(thrown->getLinearVelocity().y, -0.8F * static_cast<float>(TEST_HOVER_JUMP));
}

// A plugin sweeps a shape of its own through the world, finds the node of the body that it hits and moves that body to another place.
TEST_F(ContractBodies2DTest, APluginSweepsAShapeOfItsOwnAndMovesTheBodyThatItHits) {
    run(1);
    const auto worlds = app.engine().getClient<Worlds2DClient>();
    const auto bodies = app.engine().getClient<Bodies2DClient>();
    const auto shapes = app.engine().getClient<Shapes2DClient>();
    const HaylenHandle asked = worlds.getOfTree(crate.getTree().getKey());
    const HaylenHandle ball = shapes.create(0, {.kind = Shapes2DClient::ShapeKind::Circle, .radius = 8.0F});
    const Worlds2DClient::Hit hit = worlds.castShape(asked, ball, {.position = {-200.0F, 200.0F}}, {400.0F, 0.0F}, {.mask = ~std::uint32_t{0}});
    ASSERT_TRUE(hit.found);
    EXPECT_NEAR(hit.distance, 176.0F, 1.0F);
    EXPECT_EQ(bodies.findNode(asked, hit.body).node, crate.getKey());

    bodies.setTransform(asked, hit.body, {.position = {500.0F, 200.0F}});
    EXPECT_FALSE(worlds.castShape(asked, ball, {.position = {-200.0F, 200.0F}}, {400.0F, 0.0F}, {.mask = ~std::uint32_t{0}}).found);

    // The handle of a shape that the plugin released and of a body that is gone fail instead of reading what took their place.
    shapes.release(ball);
    EXPECT_THROW(static_cast<void>(worlds.castShape(asked, ball, {}, {1.0F, 0.0F}, {})), core::ContractError);
    physics().findBody(body)->destroy();
    EXPECT_THROW(static_cast<void>(bodies.getTransform(asked, hit.body)), core::ContractError);
}

// A contact filter runs while the backend moves the bodies, where a query would read them half moved, so the service refuses the call.
TEST_F(ContractBodies2DTest, AWorldTakesNoCallWhileItsBackendMovesTheBodies) {
    const auto worlds = app.engine().getClient<Worlds2DClient>();
    AskingListener listener(worlds, worlds.getOfTree(crate.getTree().getKey()));
    world->addContactListener(listener);
    run(60);
    world->removeContactListener(listener);
    EXPECT_EQ(listener.answer, HAYLEN_RESULT_INVALID);
}

} // namespace haylen::physics2d
