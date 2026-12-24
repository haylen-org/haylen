#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/BodyEvents3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

class VehicleComponent3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    // Gives the world of the tree a physics world with a ground, in place of the one it had.
    void makeWorld() {
        world = physics().createWorld(*nodesWorld, physics().getDefaultSettings());
        world->addBody({.type = Body3D::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {400.0F, 1.0F, 400.0F}}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
    }

    [[nodiscard]] physics3d::Physics3DPlugin& physics() {
        return app.engine().getService<physics3d::Physics3DPlugin>();
    }

    // Adds a wheel node with a model under it to the vehicle.
    nodes3d::Node3D addWheel(const nodes3d::Node3D& vehicle, const std::string& name, math::Vec3 position, const core::Json& options) {
        const nodes3d::Node3D wheel = vehicle.add({.name = name, .position = position});
        wheel.add({.name = "tire"});
        wheel.addComponent(physics().getVehicleWheelType(), options);
        return wheel;
    }

    // A car of nodes that faces negative z at the place, whose front wheels steer and whose rear wheels drive.
    Vehicle3D addCar(math::Vec3 position) {
        const nodes3d::Node3D car = tree->add({.name = "car", .position = position});
        const Vehicle3D vehicle(car.addComponent(physics().getVehicleType()));
        for (const float side : {-0.9F, 0.9F}) {
            addWheel(car, side < 0.0F ? "frontLeft" : "frontRight", {side, -0.3F, -1.4F}, {{"radius", 0.4F}, {"maxSteerAngle", 0.5F}});
        }
        for (const float side : {-0.9F, 0.9F}) {
            addWheel(car, side < 0.0F ? "rearLeft" : "rearRight", {side, -0.3F, 1.4F}, {{"radius", 0.4F}, {"driven", true}});
        }

        return vehicle;
    }

    // Steps the world and plays a frame after each step, so the late phase places the nodes as the scenes of an app see them.
    void drive(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    [[nodiscard]] static float uprightness(const nodes3d::Node3D& node) {
        return node.getWorldRotation().rotate({0.0F, 1.0F, 0.0F}).y;
    }

    // Returns the sentence that adding a vehicle with the options raises, or an empty one.
    [[nodiscard]] std::string refusal(const nodes3d::Node3D& node, const core::Json& options) {
        try {
            node.addComponent(physics().getVehicleType(), options);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture app;
    std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    std::shared_ptr<nodes3d::NodeTree3D> tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
    std::shared_ptr<PhysicsWorld3D> world;
};

TEST_F(VehicleComponent3DTest, DrivesACarOfNodesAndTurnsItsWheelModels) {
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = nodes3d::Node3D::from(car.getComponent().getNode());
    const nodes3d::Node3D tire = node.find("frontLeft/tire");

    // Without a physics world the car waits, and it builds once the world of its tree has one.
    app.frames(2, kStep);
    EXPECT_EQ(car.getWheeled(), nullptr);
    EXPECT_FALSE(car.getBody());
    makeWorld();
    drive(60);
    ASSERT_NE(car.getWheeled(), nullptr);
    EXPECT_EQ(car.getTracked(), nullptr);
    EXPECT_EQ(car.getWheeled()->getWheelCount(), 4U);
    EXPECT_TRUE(car.getWheeled()->getWheel(0).contact);
    EXPECT_GT(uprightness(node), 0.98F);

    // The throttle takes it forward along its negative z, and its node and the models of its wheels follow the chassis.
    car.setInput({.forward = 1.0F});
    drive(180);
    EXPECT_LT(node.getWorldPosition().z, -10.0F);
    EXPECT_LT(std::abs(node.getWorldPosition().x), 0.5F);
    const math::Vec3 chassis = car.getBody()->getPosition();
    EXPECT_NEAR(node.getWorldPosition().z, chassis.z, 0.5F);
    EXPECT_GT(tire.getRotation().getAngle(), 0.0F);
    EXPECT_NEAR(tire.getWorldPosition().y, 0.4F, 0.05F);
    EXPECT_NEAR(node.find("frontLeft").getPosition().z, -1.4F, 1e-6F);

    // Steering right turns the front models and then the whole car to its right, toward positive x.
    car.setInput({.forward = 0.5F, .right = 1.0F});
    drive(30);
    const math::Vec3 front = node.find("frontLeft").getWorldRotation().getInverse().rotate(tire.getWorldRotation().rotate({1.0F, 0.0F, 0.0F}));
    EXPECT_GT(std::abs(front.z), 0.1F);
    drive(90);
    EXPECT_GT(node.getWorldPosition().x, 1.0F);
    EXPECT_GT(uprightness(node), 0.95F);
}

// A ray over the car, the crate and the ground ends at the nodes of the first two, and the crate that lands on the car hears its node.
TEST_F(VehicleComponent3DTest, LeadsFromABodyBackToItsNode) {
    makeWorld();
    const nodes3d::Node3D car = nodes3d::Node3D::from(addCar({0.0F, 1.0F, 0.0F}).getComponent().getNode());
    nodes3d::Node3D crate = tree->add({.name = "crate", .position = {0.0F, 2.5F, 0.0F}});
    const nodes::Component body = crate.addComponent(physics().getBodyType());
    std::vector<nodes3d::Node3D> met;
    BodyEvents3D(body).onEvent(BodyEvents3D::Kind::ContactBegin, [&met](const BodyEvents3D::Event& event) { met.push_back(event.node); });
    drive(60);
    ASSERT_FALSE(met.empty());
    EXPECT_EQ(met.front(), car);

    // clang-format off
    const auto hitFrom = [this](math::Vec3 origin) {
        const std::optional<RaycastHit3D> hit = world->raycast({.origin = origin, .direction = {0.0F, -1.0F, 0.0F}});
        return hit ? hit->body : Body3D();
    };
    // clang-format on
    const Body3D landed = hitFrom({0.0F, 10.0F, 0.0F});
    EXPECT_EQ(physics().findNode(landed), crate);
    EXPECT_EQ(physics().findNode(hitFrom({0.0F, 10.0F, 1.5F})), car);
    const Body3D ground = hitFrom({20.0F, 10.0F, 0.0F});
    ASSERT_TRUE(ground.isValid());
    EXPECT_FALSE(physics().findNode(ground).isValid());

    crate.destroy();
    EXPECT_FALSE(physics().findNode(landed).isValid());
}

TEST_F(VehicleComponent3DTest, BuildsAgainWithItsSpeedAndLetsGoWithItsWorld) {
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = nodes3d::Node3D::from(car.getComponent().getNode());
    makeWorld();
    car.setInput({.forward = 1.0F});
    drive(120);
    const float speed = car.getBody()->getLinearVelocity().getLength();
    ASSERT_GT(speed, 5.0F);

    // A new torque builds the car again where it drives, with its speed and its input.
    nodes::Component component = car.getComponent();
    component.set("maxTorque", core::Variant::fromNumber(900.0));
    app.frames(1, kStep);
    ASSERT_NE(car.getWheeled(), nullptr);
    EXPECT_EQ(car.getWheeled()->getOptions().engine.maxTorque, 900.0F);
    EXPECT_NEAR(car.getBody()->getLinearVelocity().getLength(), speed, 0.1F);
    EXPECT_EQ(car.getWheeled()->getInput().forward, 1.0F);

    // A wheel that leaves builds it again with three wheels, and the saved car holds the property that differs from its default.
    node.find("rearRight").getComponents().front().remove();
    app.frames(1, kStep);
    EXPECT_EQ(car.getWheeled()->getWheelCount(), 3U);
    EXPECT_EQ(car.getComponent().save(), (core::Json{{"maxTorque", 900.0F}}));

    // A car that shifts by hand stays in its gear.
    component.set("gearbox", core::Variant::fromString("manual"));
    app.frames(1, kStep);
    car.getWheeled()->setGear(3);
    component.set("maxTorque", core::Variant::fromNumber(800.0));
    app.frames(1, kStep);
    EXPECT_EQ(car.getWheeled()->getOptions().engine.maxTorque, 800.0F);
    EXPECT_EQ(car.getWheeled()->getGear(), 3);

    // A physics world that is destroyed lets go of the vehicles of its tree, and the car builds again in the next physics world of its world.
    world->destroy();
    app.frames(1, kStep);
    EXPECT_EQ(car.getWheeled(), nullptr);
    makeWorld();
    app.frames(1, kStep);
    EXPECT_NE(car.getWheeled(), nullptr);
}

// The car of a node that is off leaves its world, and it builds again at rest where its node stands with the input of its driver.
TEST_F(VehicleComponent3DTest, LeavesItsWorldWhileItsNodeIsOff) {
    makeWorld();
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    nodes3d::Node3D node = nodes3d::Node3D::from(car.getComponent().getNode());
    car.setInput({.forward = 1.0F});
    drive(120);
    ASSERT_GT(car.getBody()->getLinearVelocity().getLength(), 5.0F);
    const int bodies = world->getStats().bodies;

    node.setEnabled(false);
    drive(1);
    EXPECT_FALSE(car.getBody());
    EXPECT_EQ(world->getStats().bodies, bodies - 1);

    node.setPosition({20.0F, 1.0F, 0.0F});
    node.setRotation(math::Quat::identity());
    node.setEnabled(true);
    drive(1);
    ASSERT_TRUE(car.getBody());
    EXPECT_EQ(car.getBody()->getPosition(), (math::Vec3{20.0F, 1.0F, 0.0F}));
    EXPECT_EQ(car.getBody()->getLinearVelocity(), math::Vec3{});
    EXPECT_EQ(car.getInput().forward, 1.0F);
}

// A tank whose wheels name no track says so once and waits for a change, so the error does not come back in every frame.
TEST_F(VehicleComponent3DTest, WaitsForAChangeOnceItDoesNotBuild) {
    makeWorld();
    const nodes3d::Node3D tank = tree->add({.name = "tank", .position = {0.0F, 1.2F, 0.0F}});
    const Vehicle3D vehicle(tank.addComponent(physics().getVehicleType(), {{"drive", "tracks"}}));
    std::vector<nodes3d::Node3D> wheels;
    for (const float side : {-0.9F, 0.9F}) {
        wheels.push_back(addWheel(tank, "wheel", {side, -0.3F, 0.0F}, {{"driven", true}}));
    }

    const auto update = [this] { tree->getComponents().run(nodes::Phase::LateUpdate, static_cast<float>(kStep)); };
    EXPECT_THROW(update(), std::invalid_argument);
    EXPECT_NO_THROW(update());
    EXPECT_EQ(vehicle.getTracked(), nullptr);

    for (std::size_t index = 0; index < wheels.size(); ++index) {
        nodes::Component wheel = wheels[index].getComponents().front();
        wheel.set("track", core::Variant::fromString(index == 0 ? "left" : "right"));
    }
    update();
    EXPECT_NE(vehicle.getTracked(), nullptr);
}

TEST_F(VehicleComponent3DTest, TurnsATankOfNodesOnTheSpot) {
    const nodes3d::Node3D tank = tree->add({.name = "tank", .position = {0.0F, 1.2F, 0.0F}});
    Vehicle3D vehicle(tank.addComponent(physics().getVehicleType(), {{"drive", "tracks"}, {"size", {3.4F, 1.0F, 6.4F}}, {"mass", 4000.0F}}));
    for (const float side : {-1.7F, 1.7F}) {
        for (const float z : {-2.4F, -1.2F, 0.0F, 1.2F, 2.4F}) {
            addWheel(tank, "wheel", {side, -0.5F, z}, {{"track", side < 0.0F ? "left" : "right"}, {"driven", z > 2.0F}, {"suspensionFrequency", 1.0F}});
        }
    }

    makeWorld();
    drive(60);
    ASSERT_NE(vehicle.getTracked(), nullptr);
    const math::Vec3 start = tank.getWorldPosition();
    // The right track running backward spins the tank clockwise seen from above, a turn to its right, and its node turns with the chassis.
    vehicle.setInput({.forward = 1.0F, .leftRatio = 1.0F, .rightRatio = -1.0F});
    drive(60);
    const Body3D chassis = *vehicle.getBody();
    EXPECT_LT(chassis.getAngularVelocity().y, -0.5F);
    EXPECT_GT(tank.getWorldRotation().rotate(math::Vec3::forward()).x, 0.1F);
    drive(60);
    const math::Vec3 facing = tank.getWorldRotation().rotate(math::Vec3::forward());
    EXPECT_GT(math::Vec3::dot(facing, chassis.getRotation().rotate(math::Vec3::forward())), 0.999F);
    EXPECT_LT((tank.getWorldPosition() - start).getLength(), 1.0F);
    EXPECT_GT(uprightness(tank), 0.98F);
}

// The friction of a wheel reaches the vehicle it builds: a curve for a tire, a number for a wheel of a track and the friction of a road tire without one, and a saved wheel holds only the friction it was given.
TEST_F(VehicleComponent3DTest, HandsTheFrictionOfItsWheelsToTheVehicleItBuilds) {
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = nodes3d::Node3D::from(car.getComponent().getNode());
    nodes::Component rearLeft = node.find("rearLeft").getComponents().front();
    rearLeft.set("lateralFriction", core::Variant::of(std::vector<math::Vec2>{{0.0F, 0.0F}, {0.05F, 1.4F}, {0.35F, 1.2F}}));
    makeWorld();
    drive(1);
    ASSERT_NE(car.getWheeled(), nullptr);
    const std::vector<WheeledVehicle3D::Wheel>& wheels = car.getWheeled()->getOptions().wheels;
    const auto rear = std::ranges::find_if(wheels, [](const WheeledVehicle3D::Wheel& wheel) { return wheel.position.x < 0.0F && wheel.position.z > 0.0F; });
    ASSERT_NE(rear, wheels.end());
    EXPECT_EQ(rear->lateralFriction, (std::vector<math::Vec2>{{0.0F, 0.0F}, {0.05F, 1.4F}, {0.35F, 1.2F}}));
    EXPECT_EQ(wheels.front().lateralFriction, WheeledVehicle3D::Wheel{}.lateralFriction);
    EXPECT_EQ(rearLeft.save().at("lateralFriction").size(), 3U);
    EXPECT_FALSE(node.find("frontLeft").getComponents().front().save().contains("lateralFriction"));
}

TEST_F(VehicleComponent3DTest, HandsTheFrictionOfItsTracksToTheTankItBuilds) {
    const nodes3d::Node3D tank = tree->add({.name = "tank", .position = {0.0F, 1.2F, 0.0F}});
    Vehicle3D vehicle(tank.addComponent(physics().getVehicleType(), {{"drive", "tracks"}, {"size", {3.4F, 1.0F, 6.4F}}, {"mass", 4000.0F}}));
    for (const float side : {-1.7F, 1.7F}) {
        for (const float z : {-2.4F, 2.4F}) {
            addWheel(tank, "wheel", {side, -0.5F, z}, {{"track", side < 0.0F ? "left" : "right"}, {"driven", z > 2.0F}, {"trackLateralFriction", 0.6F}});
        }
    }

    makeWorld();
    drive(1);
    ASSERT_NE(vehicle.getTracked(), nullptr);
    EXPECT_EQ(vehicle.getTracked()->getOptions().wheels.front().lateralFriction, 0.6F);
    EXPECT_EQ(vehicle.getTracked()->getOptions().wheels.front().longitudinalFriction, TrackedVehicle3D::Wheel{}.longitudinalFriction);
}

TEST_F(VehicleComponent3DTest, RefusesPropertiesAndInputsWithSentencesThatNameThem) {
    const nodes3d::Node3D car = tree->add({.name = "car"});
    EXPECT_EQ(refusal(car, {{"drive", "boat"}}), "The property \"drive\" of the \"vehicle3d\" component takes the name of one of its values.");
    EXPECT_EQ(refusal(car, {{"size", {1.0F, 2.0F}}}), "The property \"size\" of the \"vehicle3d\" component takes an array of 3 numbers.");
    EXPECT_EQ(refusal(car, {{"gearbox", "sequential"}}), "The property \"gearbox\" of the \"vehicle3d\" component takes the name of one of its values.");
    EXPECT_EQ(refusal(car, {{"wings", 2}}), "The \"vehicle3d\" component has no option \"wings\".");
    EXPECT_THROW(car.add({.name = "wheel"}).addComponent(physics().getVehicleWheelType(), {{"track", "middle"}}), std::invalid_argument);
    try {
        car.add({.name = "slick"}).addComponent(physics().getVehicleWheelType(), {{"lateralFriction", "grippy"}});
        ADD_FAILURE() << "A friction of text was taken.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The property \"lateralFriction\" of the \"vehicleWheel3d\" component takes an array.");
    }
    EXPECT_THROW(Vehicle3D(car.add({.name = "plain"}).addComponent(physics().getVehicleWheelType())), std::invalid_argument);

    Vehicle3D vehicle(car.addComponent(physics().getVehicleType()));
    EXPECT_THROW(vehicle.setInput({.forward = 2.0F}), std::invalid_argument);
    EXPECT_EQ(vehicle.getInput().forward, 0.0F);
}

} // namespace haylen::physics3d
