#include <gtest/gtest.h>

#include <cstdint>
#include <memory>

#include "TumblePlugin.h"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/Ragdolls2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Names.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Plugins of every language add ragdolls and reach those of the app through `haylen.physics2d.Ragdolls2D`, over a ground whose top is at 300 with y down.
class ContractRagdolls2DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = app.engine().getService<Physics2DPlugin>().getWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes2d::NodeTree2D>()->getKey();
        ground = world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {4000.0F, 40.0F}}), .position = {0.0F, 320.0F}});
        tumbleObject = app.engine().findObject(core::Names::intern(TEST_TUMBLE_SERVICE));
    }

    [[nodiscard]] const TestTumbleTable& tumble() const {
        return *static_cast<const TestTumbleTable*>(tumbleObject.table);
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-tumble", .entry = &haylen_plugin_c_tumble}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    std::uint64_t tree = 0;
    Body2D ground;
    HaylenObject tumbleObject{};
};

// The figure of the plugin falls onto the ground with its head held to its chest, and it leaves the world with its owner.
TEST_F(ContractRagdolls2DTest, APluginDropsAFigureAndTakesItAway) {
    HaylenHandle figure = 0;
    ASSERT_EQ(tumble().drop(tumbleObject.self, tree, {0.0F, 100.0F}, &figure, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(world->getBodyCount(), 1U + Ragdoll2D::kPartCount);
    run(240);

    const auto ragdolls = app.engine().getClient<Ragdolls2DClient>();
    const HaylenHandle asked = app.engine().getClient<Worlds2DClient>().getOfTree(tree);
    const Ragdolls2DClient::PartState head = ragdolls.getPart(asked, figure, Ragdolls2DClient::Part::Head);
    EXPECT_NE(head.joint, 0U);
    const math::Vec2 chestPlace = Body2D(world.get(), figure).getPosition();
    const math::Vec2 headPlace = Body2D(world.get(), head.body).getPosition();
    EXPECT_GT(chestPlace.y, 200.0F);
    EXPECT_LT(chestPlace.y, 300.0F);
    EXPECT_LT(math::Vec2::distance(headPlace, chestPlace), 64.0F);

    tumble().leave(tumbleObject.self);
    EXPECT_EQ(world->getBodyCount(), 1U);
}

// The plugin knows only the body of the leg that it hit, finds the figure of the app that the leg belongs to, which lost an arm before, and throws the whole rest of the figure to the right.
TEST_F(ContractRagdolls2DTest, APluginThrowsTheFigureOfTheAppWhoseLegItHit) {
    const Ragdoll2D figure = Ragdoll2D::create(*world, {.position = {0.0F, 100.0F}});
    figure.getBody(Ragdoll2D::Part::LowerArmLeft).destroy();

    HaylenHandle found = 0;
    ASSERT_EQ(tumble().hurl(tumbleObject.self, tree, figure.getBody(Ragdoll2D::Part::LowerLegRight).getId(), {600.0F, -200.0F}, &found, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(found, figure.getBody(Ragdoll2D::Part::Chest).getId());
    run(30);
    EXPECT_GT(figure.getBody(Ragdoll2D::Part::Head).getPosition().x, 150.0F);
    EXPECT_GT(figure.getBody(Ragdoll2D::Part::LowerLegLeft).getPosition().x, 150.0F);

    ASSERT_EQ(tumble().hurl(tumbleObject.self, tree, ground.getId(), {600.0F, 0.0F}, &found, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(found, 0U);
}

} // namespace haylen::physics2d
