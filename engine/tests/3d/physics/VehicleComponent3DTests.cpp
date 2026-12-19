#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/nodes/Component3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/World.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/core/VariantJson.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/plugins/Nodes3DPlugin.hpp"
#include "haylen/plugins/Physics3DPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

class VehicleComponent3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        world = physics().createWorld(physics().getDefaultSettings());
        world->addBody({.type = Body::Type::Static, .shape = world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = {400.0F, 1.0F, 400.0F}}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
        tree = app.engine().getService<plugins::Nodes3DPlugin>().createTree();
    }

    [[nodiscard]] plugins::Physics3DPlugin& physics() {
        return app.engine().getService<plugins::Physics3DPlugin>();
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
    std::shared_ptr<World> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
};

TEST_F(VehicleComponent3DTest, DrivesACarOfNodesAndTurnsItsWheelModels) {
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = car.getComponent().getNode();
    const nodes3d::Node3D tire = node.find("frontLeft/tire");

    // Without a world the car waits, and it builds once its tree joins one.
    app.frames(2, kStep);
    EXPECT_EQ(car.getWheeled(), nullptr);
    EXPECT_FALSE(car.getBody());
    physics().attachTree(tree, world);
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

TEST_F(VehicleComponent3DTest, BuildsAgainWithItsSpeedAndLetsGoWithItsWorld) {
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = car.getComponent().getNode();
    physics().attachTree(tree, world);
    car.setInput({.forward = 1.0F});
    drive(120);
    const float speed = car.getBody()->getLinearVelocity().getLength();
    ASSERT_GT(speed, 5.0F);

    // A new torque builds the car again where it drives, with its speed and its input.
    nodes3d::Component3D component = car.getComponent();
    component.set("maxTorque", core::Variant::fromNumber(900.0));
    app.frames(1, kStep);
    ASSERT_NE(car.getWheeled(), nullptr);
    EXPECT_EQ(car.getWheeled()->getOptions().engine.maxTorque, 900.0F);
    EXPECT_NEAR(car.getBody()->getLinearVelocity().getLength(), speed, 0.1F);
    EXPECT_EQ(car.getWheeled()->getInput().forward, 1.0F);

    // A wheel that leaves builds it again with three wheels, and the saved car keeps every property.
    node.find("rearRight").getComponents().front().remove();
    app.frames(1, kStep);
    EXPECT_EQ(car.getWheeled()->getWheelCount(), 3U);
    const core::Json saved = car.getComponent().save();
    EXPECT_EQ(saved.at("maxTorque"), 900.0F);
    EXPECT_EQ(saved.at("drive"), "wheels");
    EXPECT_EQ(saved.at("gearbox"), "automatic");

    // A detached tree takes its vehicles out of the world, and its nodes stay where they were.
    const int bodies = world->getStats().bodies;
    physics().detachTree(*tree);
    app.frames(1, kStep);
    EXPECT_EQ(car.getWheeled(), nullptr);
    EXPECT_EQ(world->getStats().bodies, bodies - 1);

    // A world that is destroyed lets go of the vehicles of its tree too.
    physics().attachTree(tree, world);
    app.frames(1, kStep);
    ASSERT_NE(car.getWheeled(), nullptr);
    world->destroy();
    app.frames(1, kStep);
    EXPECT_EQ(car.getWheeled(), nullptr);
}

TEST_F(VehicleComponent3DTest, TurnsATankOfNodesOnTheSpot) {
    const nodes3d::Node3D tank = tree->add({.name = "tank", .position = {0.0F, 1.2F, 0.0F}});
    Vehicle3D vehicle(tank.addComponent(physics().getVehicleType(), {{"drive", "tracks"}, {"size", {3.4F, 1.0F, 6.4F}}, {"mass", 4000.0F}}));
    for (const float side : {-1.7F, 1.7F}) {
        for (const float z : {-2.4F, -1.2F, 0.0F, 1.2F, 2.4F}) {
            addWheel(tank, "wheel", {side, -0.5F, z}, {{"track", side < 0.0F ? "left" : "right"}, {"driven", z > 2.0F}, {"suspensionFrequency", 1.0F}});
        }
    }

    physics().attachTree(tree, world);
    drive(60);
    ASSERT_NE(vehicle.getTracked(), nullptr);
    const math::Vec3 start = tank.getWorldPosition();
    // The right track running backward spins the tank clockwise seen from above, a turn to its right, and its node turns with the chassis.
    vehicle.setInput({.forward = 1.0F, .leftRatio = 1.0F, .rightRatio = -1.0F});
    drive(60);
    const Body chassis = *vehicle.getBody();
    EXPECT_LT(chassis.getAngularVelocity().y, -0.5F);
    EXPECT_GT(tank.getWorldRotation().rotate(math::Vec3::forward()).x, 0.1F);
    drive(60);
    const math::Vec3 facing = tank.getWorldRotation().rotate(math::Vec3::forward());
    EXPECT_GT(math::Vec3::dot(facing, chassis.getRotation().rotate(math::Vec3::forward())), 0.999F);
    EXPECT_LT((tank.getWorldPosition() - start).getLength(), 1.0F);
    EXPECT_GT(uprightness(tank), 0.98F);
}

// The friction of a wheel reaches the vehicle it builds: a curve for a tire, a number for a wheel of a track and the friction of a road tire without one, and a saved wheel keeps the friction it was given.
TEST_F(VehicleComponent3DTest, HandsTheFrictionOfItsWheelsToTheVehicleItBuilds) {
    Vehicle3D car = addCar({0.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = car.getComponent().getNode();
    nodes3d::Component3D rearLeft = node.find("rearLeft").getComponents().front();
    rearLeft.set("lateralFriction", core::VariantJson::read(core::Json::array({core::Json::array({0.0F, 0.0F}), core::Json::array({0.05F, 1.4F}), core::Json::array({0.35F, 1.2F})})));
    physics().attachTree(tree, world);
    drive(1);
    ASSERT_NE(car.getWheeled(), nullptr);
    const std::vector<WheeledVehicle3D::Wheel>& wheels = car.getWheeled()->getOptions().wheels;
    const auto rear = std::ranges::find_if(wheels, [](const WheeledVehicle3D::Wheel& wheel) { return wheel.position.x < 0.0F && wheel.position.z > 0.0F; });
    ASSERT_NE(rear, wheels.end());
    EXPECT_EQ(rear->lateralFriction, (std::vector<math::Vec2>{{0.0F, 0.0F}, {0.05F, 1.4F}, {0.35F, 1.2F}}));
    EXPECT_EQ(wheels.front().lateralFriction, WheeledVehicle3D::Wheel{}.lateralFriction);
    EXPECT_EQ(rearLeft.save().at("lateralFriction").size(), 3U);
    EXPECT_TRUE(node.find("frontLeft").getComponents().front().save().at("lateralFriction").is_null());

    // A tire takes no single number, so the car does not build and the error names the property.
    rearLeft.set("lateralFriction", core::Variant::fromNumber(1.0));
    drive(1);
    ASSERT_NE(app.engine().getError(), nullptr);
    EXPECT_NE(app.engine().getError()->getMessage().find("The \"lateralFriction\" of a tire is a curve of {slip, friction} points"), std::string::npos);
}

TEST_F(VehicleComponent3DTest, HandsTheFrictionOfItsTracksToTheTankItBuilds) {
    const nodes3d::Node3D tank = tree->add({.name = "tank", .position = {0.0F, 1.2F, 0.0F}});
    Vehicle3D vehicle(tank.addComponent(physics().getVehicleType(), {{"drive", "tracks"}, {"size", {3.4F, 1.0F, 6.4F}}, {"mass", 4000.0F}}));
    for (const float side : {-1.7F, 1.7F}) {
        for (const float z : {-2.4F, 2.4F}) {
            addWheel(tank, "wheel", {side, -0.5F, z}, {{"track", side < 0.0F ? "left" : "right"}, {"driven", z > 2.0F}, {"lateralFriction", 0.6F}});
        }
    }

    physics().attachTree(tree, world);
    drive(1);
    ASSERT_NE(vehicle.getTracked(), nullptr);
    EXPECT_EQ(vehicle.getTracked()->getOptions().wheels.front().lateralFriction, 0.6F);
    EXPECT_EQ(vehicle.getTracked()->getOptions().wheels.front().longitudinalFriction, TrackedVehicle3D::Wheel{}.longitudinalFriction);
}

TEST_F(VehicleComponent3DTest, RefusesPropertiesAndInputsWithSentencesThatNameThem) {
    const nodes3d::Node3D car = tree->add({.name = "car"});
    EXPECT_EQ(refusal(car, {{"drive", "boat"}}), "The property \"drive\" of \"VehicleComponent3D\" has no value named \"boat\".");
    EXPECT_EQ(refusal(car, {{"size", {1.0F, 2.0F}}}), "The property \"size\" of \"VehicleComponent3D\" takes an array of three numbers.");
    EXPECT_EQ(refusal(car, {{"gearbox", "sequential"}}), "The property \"gearbox\" of \"VehicleComponent3D\" has no value named \"sequential\".");
    EXPECT_EQ(refusal(car, {{"wings", 2}}), "The \"vehicle\" component has no property \"wings\".");
    EXPECT_THROW(car.add({.name = "wheel"}).addComponent(physics().getVehicleWheelType(), {{"track", "middle"}}), std::invalid_argument);
    try {
        car.add({.name = "slick"}).addComponent(physics().getVehicleWheelType(), {{"lateralFriction", "grippy"}});
        ADD_FAILURE() << "A friction of text was taken.";
    } catch (const std::invalid_argument& error) {
        EXPECT_EQ(std::string(error.what()), "The \"vehicleWheel\" component property \"lateralFriction\" takes a curve of {slip, friction} points for a tire, one number for a wheel of a track, or nil for the friction of a road tire or of a track.");
    }
    EXPECT_THROW(Vehicle3D(car.add({.name = "plain"}).addComponent(physics().getVehicleWheelType())), std::invalid_argument);

    Vehicle3D vehicle(car.addComponent(physics().getVehicleType()));
    EXPECT_THROW(vehicle.setInput({.forward = 2.0F}), std::invalid_argument);
    EXPECT_EQ(vehicle.getInput().forward, 0.0F);
}

} // namespace haylen::physics3d
