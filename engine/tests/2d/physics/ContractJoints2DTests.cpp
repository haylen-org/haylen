#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Bodies2DClient.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Joints2DClient.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Plugins of every language join the bodies of the app through `haylen.physics2d.Joints2D`, such as the bodies of nodes, which fall with y down.
class ContractJoints2DTest : public ::testing::Test {
  protected:
    using JointValue = Simulation2DClient::JointValue;

    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = physics().getWorld(*nodesWorld);
        crate = nodesWorld->getTree<nodes2d::NodeTree2D>()->add({.position = {0.0F, 200.0F}});
        static_cast<void>(crate.addComponent(physics().getBodyType(), {{"size", {32.0F, 32.0F}}}));
        run(1);

        asked = worlds.getOfTree(crate.getTree().getKey());
        body = app.engine().getClient<Bodies2DClient>().findOfNode(crate.getTree().getKey(), crate.getKey()).body;
        owner = lifetimes.create({});
    }

    [[nodiscard]] Physics2DPlugin& physics() {
        return app.engine().getService<Physics2DPlugin>();
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    // How a call answers that must fail.
    template <typename Call> [[nodiscard]] static HaylenResult getFailure(Call call) {
        try {
            call();
        } catch (const core::ContractError& failure) {
            return failure.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    nodes2d::Node2D crate;
    Worlds2DClient worlds{app.engine().getClient<Worlds2DClient>()};
    Joints2DClient joints{app.engine().getClient<Joints2DClient>()};
    core::LifetimesClient lifetimes{app.engine().getClient<core::LifetimesClient>()};
    HaylenHandle asked = 0;
    HaylenHandle body = 0;
    HaylenOwner owner = 0;
};

// A joint whose options stay zero besides its type, its body and its points holds the crate at the distance of the points. It falls once the owner of the joint ends.
TEST_F(ContractJoints2DTest, APluginHangsTheBodyOfANodeUntilItsOwnerEnds) {
    const HaylenHandle rope = joints.add(asked, owner, {.type = Simulation2DClient::JointType::Distance, .first = body, .point = {0.0F, 200.0F}, .secondPoint = {0.0F, 100.0F}, .hasSecondPoint = true});
    run(60);
    EXPECT_NEAR(crate.getWorldPosition().y, 200.0F, 2.0F);
    EXPECT_NEAR(joints.getValue(asked, rope, JointValue::Length), 100.0F, 2.0F);
    EXPECT_EQ(joints.getBodies(asked, rope).first, body);
    EXPECT_EQ(joints.getBodies(asked, rope).second, 0U);

    lifetimes.end(owner);
    EXPECT_EQ(getFailure([&] { static_cast<void>(joints.getType(asked, rope)); }), HAYLEN_RESULT_STALE);
    run(60);
    EXPECT_GT(crate.getWorldPosition().y, 300.0F);
}

// The motor of a hinge turns the crate at the speed that the plugin sets while it runs, a hinge that is disabled lets the crate fall, and a number that the type of the joint lacks fails.
TEST_F(ContractJoints2DTest, APluginDrivesTheMotorOfAJoint) {
    const HaylenHandle hinge = joints.add(asked, owner, {.type = Simulation2DClient::JointType::Hinge, .first = body, .point = {0.0F, 200.0F}});
    joints.setMotor(asked, hinge, {.state = Simulation2DClient::MotorState::Velocity, .targetVelocity = 2.0F, .maxTorque = 1.0e9F});
    const float before = joints.getValue(asked, hinge, JointValue::Angle);
    run(30);
    EXPECT_NEAR(joints.getValue(asked, hinge, JointValue::Angle) - before, 1.0F, 0.1F);

    EXPECT_EQ(getFailure([&] { static_cast<void>(joints.getValue(asked, hinge, JointValue::Length)); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(getFailure([&] { joints.setValue(asked, hinge, JointValue::Angle, 0.0F); }), HAYLEN_RESULT_INVALID);

    joints.disable(asked, hinge);
    EXPECT_FALSE(joints.isEnabled(asked, hinge));
    const float held = Body2D(world.get(), body).getPosition().y;
    run(30);
    EXPECT_GT(Body2D(world.get(), body).getPosition().y, held + 50.0F);
    joints.enable(asked, hinge);
    EXPECT_TRUE(joints.isEnabled(asked, hinge));
}

// The step in which a joint breaks tells it with the load in the list of its events, and the handle of the joint is gone by then.
TEST_F(ContractJoints2DTest, AListenerHearsWhichJointBroke) {
    std::vector<HaylenHandle> broken;
    float force = 0.0F;
    // clang-format off
    worlds.listen(asked, core::ContractCallback::make<Worlds2DClient::StepEvents>([&broken, &force](const Worlds2DClient::StepEvents& step) {
        for (const HaylenPhysics2DWorlds2DEvent& event : step.events) {
            if (event.kind == HAYLEN_PHYSICS2D_WORLDS2D_EVENT_KIND_JOINT_BREAK) {
                broken.push_back(event.joint);
                force = event.load.force;
            }
        }
    }), owner);
    // clang-format on
    const HaylenHandle thread = joints.add(asked, owner, {.type = Simulation2DClient::JointType::Fixed, .first = body, .point = {0.0F, 200.0F}});
    run(5);
    EXPECT_TRUE(broken.empty());
    EXPECT_EQ(joints.getBreakLimits(asked, thread).force, 0.0F);
    joints.setBreakLimits(asked, thread, {.force = 1.0F});
    run(5);
    EXPECT_EQ(broken, std::vector<HaylenHandle>{thread});
    EXPECT_GT(force, 1.0F);
    EXPECT_EQ(getFailure([&] { joints.remove(asked, thread); }), HAYLEN_RESULT_STALE);
}

// A joint that the app made itself reaches a plugin through the list of its body and as an object, and the plugin takes it out.
TEST_F(ContractJoints2DTest, APluginReachesAndRemovesAJointOfTheApp) {
    Joint2D made = world->addJoint(Joint2D::Type::Fixed, Body2D(world.get(), body), std::nullopt, {.point = {0.0F, 200.0F}});
    std::vector<HaylenHandle> found;
    // clang-format off
    const HaylenSink sink{.write = [](void* list, const void* item) { static_cast<std::vector<HaylenHandle>*>(list)->push_back(static_cast<const HaylenPhysics2DSimulation2DJointEntry*>(item)->joint); }, .user = &found};
    // clang-format on
    joints.listJoints(asked, body, sink);
    ASSERT_EQ(found, std::vector<HaylenHandle>{made.getId()});

    const Joints2DClient::JointOfWorld taken = joints.fromInstance({.type = app.engine().getTypes().get<Joint2D>().getId(), .pointer = &made});
    EXPECT_EQ(taken.world, asked);
    EXPECT_EQ(taken.joint, made.getId());
    EXPECT_EQ(*static_cast<const Joint2D*>(joints.getInstance(asked, found.front()).pointer), made);

    joints.remove(asked, found.front());
    EXPECT_FALSE(made.isValid());
}

} // namespace haylen::physics2d
