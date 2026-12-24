#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Backend3DClient.hpp"
#include "haylen/3d/physics/Bodies3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/Characters3DClient.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Joints3DClient.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Shapes3DClient.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// Plugins of every language join the bodies of the app through `haylen.physics3d.Joints3D`, such as the ball of a node, which hangs two meters above the origin.
class ContractJoints3DTest : public ::testing::Test {
  protected:
    using JointType = Simulation3DClient::JointType;
    using JointValue = Simulation3DClient::JointValue;

    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = physics().getWorld(*nodesWorld);
        ball = nodesWorld->getTree<nodes3d::NodeTree3D>()->add({.position = {0.0F, 2.0F, 0.0F}});
        static_cast<void>(ball.addComponent(physics().getBodyType(), {{"shape", "sphere"}, {"size", {0.5F, 0.5F, 0.5F}}}));
        run(1);

        asked = worlds.getOfTree(ball.getTree().getKey());
        body = app.engine().getClient<Bodies3DClient>().findOfNode(ball.getTree().getKey(), ball.getKey()).body;
        owner = lifetimes.create({});
    }

    [[nodiscard]] Physics3DPlugin& physics() {
        return app.engine().getService<Physics3DPlugin>();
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
    std::shared_ptr<PhysicsWorld3D> world;
    nodes3d::Node3D ball;
    Worlds3DClient worlds{app.engine().getClient<Worlds3DClient>()};
    Joints3DClient joints{app.engine().getClient<Joints3DClient>()};
    core::LifetimesClient lifetimes{app.engine().getClient<core::LifetimesClient>()};
    HaylenHandle asked = 0;
    HaylenHandle body = 0;
    HaylenOwner owner = 0;
};

// A joint whose options stay zero besides its type, its body and its points holds the ball at the distance of the points. It falls once the owner of the joint ends.
TEST_F(ContractJoints3DTest, APluginHangsTheBodyOfANodeUntilItsOwnerEnds) {
    const HaylenHandle rope = joints.add(asked, owner, {.type = JointType::Distance, .first = body, .point = {0.0F, 2.0F, 0.0F}, .secondPoint = {0.0F, 3.0F, 0.0F}, .hasSecondPoint = true});
    run(60);
    EXPECT_NEAR(ball.getWorldPosition().y, 2.0F, 0.02F);
    EXPECT_NEAR(joints.getValue(asked, rope, JointValue::Length), 1.0F, 0.02F);
    EXPECT_EQ(joints.getBodies(asked, rope).first, body);
    EXPECT_EQ(joints.getBodies(asked, rope).second, 0U);

    lifetimes.end(owner);
    EXPECT_EQ(getFailure([&] { static_cast<void>(joints.getType(asked, rope)); }), HAYLEN_RESULT_STALE);
    run(60);
    EXPECT_LT(ball.getWorldPosition().y, 0.0F);
}

// The motor of a hinge turns the ball at the speed that the plugin sets while it runs, a hinge that is disabled lets the ball fall, and a number that the type of the joint lacks fails.
TEST_F(ContractJoints3DTest, APluginDrivesAndDisablesAJoint) {
    const HaylenHandle hinge = joints.add(asked, owner, {.type = JointType::Hinge, .first = body, .point = {0.0F, 2.0F, 0.0F}, .axis = {0.0F, 1.0F, 0.0F}, .normal = {1.0F, 0.0F, 0.0F}});
    joints.setMotor(asked, hinge, Simulation3DClient::MotorSlot::Main, {.state = Simulation3DClient::MotorState::Velocity, .targetVelocity = 2.0F, .maxTorque = 1.0e6F});
    const float before = joints.getValue(asked, hinge, JointValue::Angle);
    run(30);
    EXPECT_NEAR(joints.getValue(asked, hinge, JointValue::Angle) - before, 1.0F, 0.1F);
    EXPECT_NEAR(ball.getWorldPosition().y, 2.0F, 0.02F);
    EXPECT_EQ(getFailure([&] { static_cast<void>(joints.getValue(asked, hinge, JointValue::Length)); }), HAYLEN_RESULT_INVALID);

    joints.disable(asked, hinge);
    run(30);
    EXPECT_LT(ball.getWorldPosition().y, 1.5F);
}

// The step in which a joint breaks tells it with the load in the list of its events, and the handle of the joint is gone by then.
TEST_F(ContractJoints3DTest, AListenerHearsWhichJointBroke) {
    std::vector<HaylenHandle> broken;
    float force = 0.0F;
    // clang-format off
    worlds.listen(asked, core::ContractCallback::make<Worlds3DClient::StepEvents>([&broken, &force](const Worlds3DClient::StepEvents& step) {
        for (const HaylenPhysics3DWorlds3DEvent& event : step.events) {
            if (event.kind == HAYLEN_PHYSICS3D_WORLDS3D_EVENT_KIND_JOINT_BREAK) {
                broken.push_back(event.joint);
                force = event.load.force;
            }
        }
    }), owner);
    // clang-format on
    const HaylenHandle thread = joints.add(asked, owner, {.type = JointType::Fixed, .first = body, .point = {0.0F, 2.0F, 0.0F}});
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
TEST_F(ContractJoints3DTest, APluginReachesAndRemovesAJointOfTheApp) {
    Joint3D made = world->addJoint(Joint3D::Type::Point, Body3D(world.get(), world->getKey(), body), std::nullopt, {.point = {0.0F, 2.0F, 0.0F}});
    std::vector<HaylenHandle> found;
    // clang-format off
    const HaylenSink sink{.write = [](void* list, const void* item) { static_cast<std::vector<HaylenHandle>*>(list)->push_back(static_cast<const HaylenPhysics3DSimulation3DJointEntry*>(item)->joint); }, .user = &found};
    // clang-format on
    joints.listJoints(asked, body, sink);
    ASSERT_EQ(found, std::vector<HaylenHandle>{made.getId()});
    EXPECT_EQ(joints.fromInstance({.type = app.engine().getTypes().get<Joint3D>().getId(), .pointer = &made}).joint, made.getId());
    EXPECT_EQ(*static_cast<const Joint3D*>(joints.getInstance(asked, found.front()).pointer), made);

    joints.remove(asked, found.front());
    EXPECT_FALSE(made.isValid());
}

// The character that the C++ code of the app walks reaches a plugin through the list of its world and through its body, by the same handle, which turns stale once the plugin takes the character out.
TEST_F(ContractJoints3DTest, APluginReachesTheCharacterOfTheApp) {
    const auto hero = std::make_shared<Character3D>(*world, Character3D::Options{.shape = world->getBackend().createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.5F}}), .position = {5.0F, 1.0F, 0.0F}});
    const auto characters = app.engine().getClient<Characters3DClient>();
    std::vector<HaylenHandle> found;
    // clang-format off
    const HaylenSink sink{.write = [](void* list, const void* item) { static_cast<std::vector<HaylenHandle>*>(list)->push_back(static_cast<const HaylenPhysics3DCharacters3DCharacterEntry*>(item)->character); }, .user = &found};
    // clang-format on
    characters.listCharacters(asked, sink);
    ASSERT_EQ(found.size(), 1U);
    EXPECT_EQ(characters.fromInstance({.type = app.engine().getTypes().get<Character3D>().getId(), .pointer = hero.get()}), found.front());
    ASSERT_TRUE(hero->getBody());
    EXPECT_EQ(characters.findOfBody(asked, hero->getBody()->getId()), found.front());
    EXPECT_EQ(characters.findOfBody(asked, body), 0U);

    characters.setVelocity(found.front(), {2.0F, 0.0F, 0.0F});
    EXPECT_EQ(hero->getVelocity(), math::Vec3(2.0F, 0.0F, 0.0F));
    characters.release(found.front());
    EXPECT_FALSE(hero->isValid());
    EXPECT_EQ(getFailure([&] { static_cast<void>(characters.getVelocity(found.front())); }), HAYLEN_RESULT_STALE);
}

// A character of the default options falls onto a floor and walks along it at the velocity that the plugin gives it, while a rigid one refuses what only the other kind has, and both go with their world.
TEST_F(ContractJoints3DTest, APluginWalksACharacterOverTheFloor) {
    const auto characters = app.engine().getClient<Characters3DClient>();
    const auto shapes = app.engine().getClient<Shapes3DClient>();
    const nodes3d::Node3D floor = nodesWorld->getTree<nodes3d::NodeTree3D>()->add({.position = {0.0F, -0.5F, 0.0F}});
    static_cast<void>(floor.addComponent(physics().getBodyType(), {{"type", "static"}, {"shape", "box"}, {"size", {40.0F, 1.0F, 40.0F}}}));
    run(1);

    Characters3DClient::Options options = characters.getDefaultOptions();
    EXPECT_EQ(getFailure([&] { static_cast<void>(characters.create(asked, owner, options)); }), HAYLEN_RESULT_STALE);
    options.shape = shapes.create(owner, {.kind = Backend3DClient::ShapeKind::Sphere, .density = 1000.0F, .radius = 0.5F});
    options.position = {5.0F, 1.0F, 0.0F};
    const HaylenHandle walker = characters.create(asked, owner, options);
    run(60);
    EXPECT_EQ(characters.getGround(walker).state, CharacterMotion3DClient::GroundState::OnGround);
    characters.setVelocity(walker, {1.0F, 0.0F, 0.0F});
    run(60);
    EXPECT_NEAR(characters.getTransform(walker).position.x, 6.0F, 0.1F);
    EXPECT_NEAR(characters.getTransform(walker).position.y, 0.5F, 0.1F);

    Characters3DClient::RigidOptions rigidOptions = characters.getDefaultRigidOptions();
    rigidOptions.shape = options.shape;
    rigidOptions.position = {-5.0F, 1.0F, 0.0F};
    const HaylenHandle rigid = characters.createRigid(asked, owner, rigidOptions);
    EXPECT_TRUE(characters.isRigid(rigid));
    EXPECT_EQ(getFailure([&] { characters.configure(rigid, options); }), HAYLEN_RESULT_INVALID);

    world->destroy();
    EXPECT_EQ(getFailure([&] { static_cast<void>(characters.getVelocity(walker)); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(getFailure([&] { static_cast<void>(characters.getVelocity(rigid)); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::physics3d
