#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <utility>
#include <vector>

#include "StuntPlugin.h"
#include "haylen/3d/animation/Skeleton3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/3d/physics/Ragdolls3DClient.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Names.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// Plugins of every language add ragdolls and reach those of the app through `haylen.physics3d.Ragdolls3D`, over a floor whose top is at zero.
class ContractRagdolls3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = app.engine().getService<Physics3DPlugin>().getWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>()->getKey();
        static_cast<void>(world->addBody({.type = Body3D::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {40.0F, 1.0F, 40.0F}}}), .position = {0.0F, -0.5F, 0.0F}}));
        stuntObject = app.engine().findObject(core::Names::intern(TEST_STUNT_SERVICE));
    }

    [[nodiscard]] const TestStuntTable& stunt() const {
        return *static_cast<const TestStuntTable*>(stuntObject.table);
    }

    // Makes the figure of the C++ code of the app, a trunk with a head half a meter above it, whose trunk is at the place.
    [[nodiscard]] std::shared_ptr<Ragdoll3D> makeFigure(math::Vec3 place) const {
        std::vector<animation3d::Skeleton3D::Bone> bones(2);
        bones[0].name = "trunk";
        bones[1] = {.name = "head", .parent = 0, .rest = {.position = {0.0F, 0.5F, 0.0F}}};
        const std::shared_ptr<const CollisionShape3D> ball = world->getBackend().createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.2F}});
        return std::make_shared<Ragdoll3D>(*world, Ragdoll3D::Options{.skeleton = std::make_shared<const animation3d::Skeleton3D>(std::move(bones)), .parts = {{.bone = "trunk", .shape = ball}, {.bone = "head", .shape = ball}}, .placement = {.position = place}});
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-stunt", .entry = &haylen_plugin_c_stunt}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld3D> world;
    std::uint64_t tree = 0;
    HaylenObject stuntObject{};
};

// The figure of the plugin falls onto the floor with its head held to its trunk, and it leaves the world with its owner.
TEST_F(ContractRagdolls3DTest, APluginDropsAFigureAndTakesItAway) {
    const auto bodies = world->getStats().bodies;
    HaylenHandle figure = 0;
    ASSERT_EQ(stunt().drop(stuntObject.self, tree, {0.0F, 2.0F, 0.0F}, &figure, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(world->getStats().bodies, bodies + 2);
    run(240);

    const auto ragdolls = app.engine().getClient<Ragdolls3DClient>();
    const HaylenHandle asked = app.engine().getClient<Worlds3DClient>().getOfTree(tree);
    ASSERT_EQ(ragdolls.getPartCount(asked, figure), 2U);
    const math::Vec3 trunk = Body3D(world.get(), world->getKey(), ragdolls.getPart(asked, figure, 0).body).getPosition();
    const math::Vec3 head = Body3D(world.get(), world->getKey(), ragdolls.getPart(asked, figure, 1).body).getPosition();
    EXPECT_NEAR(trunk.y, 0.2F, 0.05F);
    EXPECT_NEAR((head - trunk).getLength(), 0.5F, 0.05F);

    stunt().leave(stuntObject.self);
    EXPECT_EQ(world->getStats().bodies, bodies);
}

// The plugin knows only the body of the head that it hit, finds the figure of the app that the head belongs to and lets the whole figure fall, which stood as its animation held it until then.
TEST_F(ContractRagdolls3DTest, APluginDropsTheFigureOfTheAppWhoseHeadItHit) {
    const std::shared_ptr<Ragdoll3D> figure = makeFigure({0.0F, 3.0F, 0.0F});
    figure->setKinematic(true);
    run(30);
    EXPECT_NEAR(figure->getBody(0).getPosition().y, 3.0F, 1.0e-4F);

    HaylenHandle found = 0;
    ASSERT_EQ(stunt().knock(stuntObject.self, tree, figure->getBody(1).getId(), &found, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(found, figure->getBody(0).getId());
    EXPECT_FALSE(figure->isKinematic());
    run(120);
    EXPECT_LT(figure->getBody(0).getPosition().y, 1.0F);

    const Body3D stone = world->addBody({.type = Body3D::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.2F}}), .position = {5.0F, 1.0F, 0.0F}});
    ASSERT_EQ(stunt().knock(stuntObject.self, tree, stone.getId(), &found, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(found, 0U);
}

} // namespace haylen::physics3d
