#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "GatePlugin.h"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics {

// A plugin of C takes part in the contacts of the worlds of both dimensions on the threads of their steps: it lets a body pass, changes the bounce of the others and leaves again.
class ContactFiltersTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kBalls = 80;

    static void keep(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    [[nodiscard]] HaylenResult guard(TestGateDimension dimension, std::uint64_t tree, HaylenHandle ghost, float restitution) {
        return static_cast<const TestGateTable*>(gate.table)->guard(gate.self, dimension, tree, ghost, restitution, &failure);
    }
    [[nodiscard]] HaylenResult open() {
        return static_cast<const TestGateTable*>(gate.table)->open(gate.self, &failure);
    }

    [[nodiscard]] std::shared_ptr<nodes::World> makeWorld() {
        return app.engine().getService<nodes::NodesPlugin>().createWorld();
    }

    // Drops many balls onto a floor in a new world with a filter that makes them bounce, and returns where they are after two seconds.
    [[nodiscard]] std::vector<math::Vec2> dropBalls() {
        const std::shared_ptr<nodes::World> world = makeWorld();
        const std::shared_ptr<physics2d::PhysicsWorld2D> flat = app.engine().getService<physics2d::Physics2DPlugin>().getWorld(*world);
        static_cast<void>(flat->addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{.size = {2000.0F, 40.0F}})}));
        const auto ball = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Circle{.radius = 12.0F});
        std::vector<physics2d::Body2D> balls;
        for (int index = 0; index < kBalls; ++index) {
            const auto column = static_cast<float>(index % 10);
            const auto row = static_cast<float>(index / 10);
            balls.push_back(flat->addBody({.shape = ball, .position = {column * 23.0F + row * 3.0F, -80.0F - row * 30.0F}}));
        }

        EXPECT_EQ(guard(TEST_GATE_DIMENSION_2D, world->getTree<nodes2d::NodeTree2D>()->getKey(), 0, 0.5F), HAYLEN_RESULT_OK) << message;
        for (int step = 0; step < 120; ++step) {
            flat->step(kStep);
        }

        std::vector<math::Vec2> places;
        for (const physics2d::Body2D& body : balls) {
            places.push_back(body.getPosition());
        }

        return places;
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-gate", .entry = &haylen_plugin_c_gate}}}};
    HaylenObject gate = app.engine().findObject(core::Names::intern(TEST_GATE_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
};

// The first ball passes through the floor and the second one bounces back at its speed, while a ball that comes once the filter left lands.
TEST_F(ContactFiltersTest, APluginOfCRefusesAndChangesTheContactsOf2D) {
    const std::shared_ptr<nodes::World> world = makeWorld();
    const std::shared_ptr<physics2d::PhysicsWorld2D> flat = app.engine().getService<physics2d::Physics2DPlugin>().getWorld(*world);
    flat->setGravity({});
    static_cast<void>(flat->addBody({.type = physics2d::Body2D::Type::Static, .shape = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Box{.size = {800.0F, 20.0F}})}));
    const auto ball = physics2d::CollisionShape2D::make(physics2d::CollisionShape2D::Circle{.radius = 10.0F});
    const physics2d::Body2D ghost = flat->addBody({.shape = ball, .position = {-100.0F, -60.0F}, .linearVelocity = {0.0F, 200.0F}});
    const physics2d::Body2D bouncy = flat->addBody({.shape = ball, .position = {100.0F, -60.0F}, .linearVelocity = {0.0F, 200.0F}});
    ASSERT_EQ(guard(TEST_GATE_DIMENSION_2D, world->getTree<nodes2d::NodeTree2D>()->getKey(), ghost.getId(), 1.0F), HAYLEN_RESULT_OK) << message;
    for (int step = 0; step < 60; ++step) {
        flat->step(kStep);
    }

    EXPECT_GT(ghost.getPosition().y, 100.0F);
    EXPECT_LT(bouncy.getLinearVelocity().y, -150.0F);

    ASSERT_EQ(open(), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(open(), HAYLEN_RESULT_STALE);
    const physics2d::Body2D last = flat->addBody({.shape = ball, .position = {0.0F, -60.0F}, .linearVelocity = {0.0F, 200.0F}});
    for (int step = 0; step < 60; ++step) {
        flat->step(kStep);
    }

    EXPECT_LT(last.getPosition().y, 0.0F);
    EXPECT_GT(last.getLinearVelocity().y, -50.0F);
}

TEST_F(ContactFiltersTest, APluginOfCRefusesAndChangesTheContactsOf3D) {
    const std::shared_ptr<nodes::World> world = makeWorld();
    auto& plugin = app.engine().getService<physics3d::Physics3DPlugin>();
    const std::shared_ptr<physics3d::PhysicsWorld3D> deep = plugin.getWorld(*world);
    deep->setGravity({});
    static_cast<void>(deep->addBody({.type = physics3d::Body3D::Type::Static, .shape = plugin.createShape({.geometry = physics3d::CollisionShape3D::Box{.size = {20.0F, 0.5F, 20.0F}}})}));
    const auto ball = plugin.createShape({.geometry = physics3d::CollisionShape3D::Sphere{.radius = 0.25F}});
    const physics3d::Body3D ghost = deep->addBody({.shape = ball, .position = {-2.0F, 1.5F, 0.0F}, .linearVelocity = {0.0F, -4.0F, 0.0F}});
    const physics3d::Body3D bouncy = deep->addBody({.shape = ball, .position = {2.0F, 1.5F, 0.0F}, .linearVelocity = {0.0F, -4.0F, 0.0F}});
    ASSERT_EQ(guard(TEST_GATE_DIMENSION_3D, world->getTree<nodes3d::NodeTree3D>()->getKey(), ghost.getId(), 1.0F), HAYLEN_RESULT_OK) << message;
    for (int step = 0; step < 60; ++step) {
        deep->step(kStep);
    }

    EXPECT_LT(ghost.getPosition().y, -1.0F);
    EXPECT_GT(bouncy.getLinearVelocity().y, 3.0F);

    ASSERT_EQ(open(), HAYLEN_RESULT_OK) << message;
    const physics3d::Body3D last = deep->addBody({.shape = ball, .position = {0.0F, 1.5F, 0.0F}, .linearVelocity = {0.0F, -4.0F, 0.0F}});
    for (int step = 0; step < 60; ++step) {
        deep->step(kStep);
    }

    EXPECT_GT(last.getPosition().y, 0.0F);
    EXPECT_LT(last.getLinearVelocity().y, 1.0F);
}

// The threads of a step ask the filter in any order, and its answers depend on the contact alone, so the same scene ends the same to the bit.
TEST_F(ContactFiltersTest, TheSameSceneWithAFilterEndsTheSameToTheBit) {
    EXPECT_EQ(dropBalls(), dropBalls());
}

} // namespace haylen::physics
