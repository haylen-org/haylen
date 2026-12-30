#include <format>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics3d {

class PhysicsVehicle3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
        return backend->createShape({.geometry = std::move(geometry)});
    }

    // A floor whose top lies at zero, a kilometer wide.
    Body3D addFloor(PhysicsWorld3D& world) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {1000.0F, 1.0F, 1000.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
    }

    // A car of four wheels that faces negative z, drives its front wheels, steers them, holds its rear wheels with the hand brake and keeps from rolling with two anti-roll bars.
    [[nodiscard]] WheeledVehicle3D::Options car() const {
        WheeledVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}), .position = {0.0F, 1.0F, 0.0F}, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            const bool front = position.z < 0.0F;
            options.wheels.push_back({.position = position, .maxSteerAngle = front ? 0.5F : 0.0F, .maxHandBrakeTorque = front ? 0.0F : 4000.0F});
        }

        options.differentials.push_back({.leftWheel = 0, .rightWheel = 1});
        options.antiRollBars = {{.leftWheel = 0, .rightWheel = 1}, {.leftWheel = 2, .rightWheel = 3}};
        return options;
    }

    // Which wheels of a car the engine drives.
    enum class Layout {
        Front,
        Rear,
        All,
    };

    // How a vehicle takes a hard turn: the least that its up points up, the largest angle between where it heads and where it goes, and how far it turned around its up.
    struct Turn {
        float lowest = 1.0F;
        float slide = 0.0F;
        float turned = 0.0F;
    };

    // A road car of 1300 kilograms at its real size, with its center of mass 0.47 meters above the ground over a track of 1.6 meters, whose front wheels steer and whose layout says which wheels drive. The rear tires take the lateral friction when it is given.
    [[nodiscard]] WheeledVehicle3D::Options roadCar(Layout layout, const std::vector<math::Vec2>& rearLateral = {}) const {
        WheeledVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {1.6F, 0.6F, 4.2F}}), .position = {0.0F, 0.7F, 0.0F}, .mass = 1300.0F, .centerOfMass = math::Vec3{0.0F, -0.15F, 0.0F}};
        for (const math::Vec3 position : {math::Vec3{-0.8F, -0.1F, -1.35F}, math::Vec3{0.8F, -0.1F, -1.35F}, math::Vec3{-0.8F, -0.1F, 1.35F}, math::Vec3{0.8F, -0.1F, 1.35F}}) {
            const bool front = position.z < 0.0F;
            WheeledVehicle3D::Wheel wheel{.position = position, .suspensionMinLength = 0.1F, .suspensionMaxLength = 0.3F, .radius = 0.33F, .width = 0.22F, .maxSteerAngle = front ? 0.5F : 0.0F};
            if (!front && !rearLateral.empty()) {
                wheel.lateralFriction = rearLateral;
            }
            options.wheels.push_back(wheel);
        }

        const WheeledVehicle3D::Differential frontAxle{.leftWheel = 0, .rightWheel = 1};
        const WheeledVehicle3D::Differential rearAxle{.leftWheel = 2, .rightWheel = 3};
        options.differentials = layout == Layout::Front ? std::vector{frontAxle} : layout == Layout::Rear ? std::vector{rearAxle} : std::vector{frontAxle, rearAxle};
        for (WheeledVehicle3D::Differential& differential : options.differentials) {
            differential.engineTorqueRatio = 1.0F / static_cast<float>(options.differentials.size());
        }

        options.antiRollBars = {{.leftWheel = 0, .rightWheel = 1}, {.leftWheel = 2, .rightWheel = 3}};
        return options;
    }

    // Drives the car straight up to the speed in meters per second, then holds the full lock to the right with the throttle for five seconds, in the gear when it is given.
    [[nodiscard]] Turn turnHard(WheeledVehicle3D::Options options, float speed, float throttle, std::optional<int> gear = std::nullopt) {
        if (gear) {
            options.gearbox.mode = VehicleGearbox3D::Mode::Manual;
        }

        PhysicsWorld3D world({}, backend);
        addFloor(world);
        WheeledVehicle3D vehicle(world, options);
        drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
        if (gear) {
            vehicle.setGear(1);
        }

        vehicle.setInput({.forward = 1.0F});
        for (int step = 0; step < 900 && vehicle.getBody().getLinearVelocity().getLength() < speed; ++step) {
            world.step(kStep);
        }

        if (gear) {
            vehicle.setGear(*gear);
        }

        vehicle.setInput({.forward = throttle, .right = 1.0F});
        return follow(world, vehicle, 300);
    }

    // The car of the guide with every default, of 1500 kilograms, whose layout says which wheels drive.
    [[nodiscard]] WheeledVehicle3D::Options plainCar(Layout layout) const {
        WheeledVehicle3D::Options options = car();
        options.wheels.clear();
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            WheeledVehicle3D::Wheel wheel{.position = position};
            wheel.maxSteerAngle = position.z < 0.0F ? wheel.maxSteerAngle : 0.0F;
            options.wheels.push_back(wheel);
        }

        options.differentials = roadCar(layout).differentials;
        return options;
    }

    // Drives the car the way a keyboard does, on a floor that names no friction: the full throttle up to the speed in meters per second, the full lock to the right until it turned a quarter, with the throttle held or let go, and the full throttle straight on for two seconds.
    [[nodiscard]] Turn turnCorner(const WheeledVehicle3D::Options& options, float speed, bool held) {
        PhysicsWorld3D world({}, backend);
        world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {1000.0F, 1.0F, 1000.0F}}), .position = {0.0F, -0.5F, 0.0F}});
        WheeledVehicle3D vehicle(world, options);
        drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
        vehicle.setInput({.forward = 1.0F});
        for (int step = 0; step < 1200 && vehicle.getBody().getLinearVelocity().getLength() < speed; ++step) {
            world.step(kStep);
        }

        Turn corner;
        const auto add = [&corner](const Turn& part) { corner = {.lowest = std::min(corner.lowest, part.lowest), .slide = std::max(corner.slide, part.slide), .turned = corner.turned + part.turned}; };
        vehicle.setInput({.forward = held ? 1.0F : 0.0F, .right = 1.0F});
        for (int step = 0; step < 600 && corner.turned > -math::Math::kPi / 2.0F; ++step) {
            add(follow(world, vehicle, 1));
        }

        vehicle.setInput({.forward = 1.0F});
        add(follow(world, vehicle, 120));
        return corner;
    }

    // The throttle that drives the rear wheels of the road car in the gear with the grip of the inside one, times the share.
    // In a turn at the limit of its tires the car leans on its outside wheels, which leaves the inside rear one a quarter of the weight less half of what the turn moves across an axle.
    [[nodiscard]] static float rearThrottle(const WheeledVehicle3D::Options& options, int gear, float share) {
        const float friction = std::sqrt(options.wheels[2].longitudinalFriction[1].y);
        const float height = 0.47F;
        const float track = options.wheels[3].position.x - options.wheels[2].position.x;
        const float inside = options.mass * math::Math::kStandardGravity * (0.25F - 0.5F * friction * height / track);
        const float ratio = options.gearbox.gearRatios[static_cast<std::size_t>(gear - 1)] * options.differentials[0].ratio;
        return share * 2.0F * friction * inside * options.wheels[2].radius / (options.engine.maxTorque * ratio);
    }

    // How a vehicle stopped: how far it went from the first touch of its brake, and the least and the most that each of its wheels slipped over the point of the floor it touches while it went faster than a walk.
    struct Stop {
        struct Slip {
            float least = std::numeric_limits<float>::max();
            float most = 0.0F;
        };

        float distance = 0.0F;
        std::vector<Slip> slips;
    };

    // Rolls the vehicle over the floor at the speed in meters per second with its engine out of gear, then holds the input until it stands. The body takes no damping, so only the brake and the floor stop it. The slips count from the fifth step on, once the brake stopped the turning of the wheels that it locks.
    template <typename Vehicle> [[nodiscard]] Stop brake(typename Vehicle::Options options, float speed, const typename Vehicle::Input& input) {
        PhysicsWorld3D world({}, backend);
        addFloor(world);
        options.gearbox.mode = VehicleGearbox3D::Mode::Manual;
        Vehicle vehicle(world, options);
        vehicle.getBody().setLinearDamping(0.0F);
        vehicle.setGear(0);
        for (int step = 0; step < 120; ++step) {
            vehicle.getBody().setLinearVelocity({0.0F, vehicle.getBody().getLinearVelocity().y, -speed});
            world.step(kStep);
        }

        Stop stop{.slips = std::vector<typename Stop::Slip>(options.wheels.size())};
        const math::Vec3 start = vehicle.getBody().getPosition();
        vehicle.setInput(input);
        for (int step = 0; step < 600 && vehicle.getBody().getLinearVelocity().getLength() > 0.05F; ++step) {
            world.step(kStep);
            for (std::size_t wheel = 0; step >= 4 && wheel < stop.slips.size(); ++wheel) {
                const VehicleWheelState3D state = vehicle.getWheel(wheel);
                const float moving = -vehicle.getBody().getVelocityAt(state.contactPoint).z;
                if (!state.contact || moving <= 1.0F) {
                    continue;
                }

                const float slip = std::abs(state.angularVelocity * options.wheels[wheel].radius - moving) / moving;
                stop.slips[wheel].least = std::min(stop.slips[wheel].least, slip);
                stop.slips[wheel].most = std::max(stop.slips[wheel].most, slip);
            }
        }

        EXPECT_LT(vehicle.getBody().getLinearVelocity().getLength(), 0.1F);
        stop.distance = (vehicle.getBody().getPosition() - start).getLength();
        return stop;
    }

    // Steps the world and records how the vehicle takes the turn it is in.
    template <typename Vehicle> [[nodiscard]] static Turn follow(PhysicsWorld3D& world, const Vehicle& vehicle, int steps) {
        Turn turn;
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
            const Body3D body = vehicle.getBody();
            const math::Vec3 velocity = body.getLinearVelocity();
            const float along = math::Vec3::dot(velocity, body.getRotation().rotate(math::Vec3::forward()));
            const float across = math::Vec3::dot(velocity, body.getRotation().rotate({1.0F, 0.0F, 0.0F}));
            if (velocity.getLength() > 1.0F) {
                turn.slide = std::max(turn.slide, std::abs(std::atan2(across, std::abs(along))));
            }

            turn.lowest = std::min(turn.lowest, uprightness(vehicle));
            turn.turned += body.getAngularVelocity().y * kStep;
        }

        return turn;
    }

    // A motorcycle of two wheels, the front one first, that faces negative z and drives its rear wheel.
    [[nodiscard]] WheeledVehicle3D::Options motorcycle() const {
        WheeledVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {0.4F, 0.6F, 1.6F}}), .position = {0.0F, 1.0F, 0.0F}, .mass = 240.0F, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        options.wheels = {{.position = {0.0F, -0.3F, -0.75F}, .maxSteerAngle = 0.5F}, {.position = {0.0F, -0.3F, 0.75F}, .maxSteerAngle = 0.0F}};
        options.engine.maxTorque = 150.0F;
        options.differentials.push_back({.leftWheel = std::nullopt, .rightWheel = 1});
        options.lean = WheeledVehicle3D::Lean{};
        return options;
    }

    // A tank of five wheels on each track that faces negative z and drives each track by its rearmost wheel.
    [[nodiscard]] TrackedVehicle3D::Options tank() const {
        TrackedVehicle3D::Options options{.shape = make(CollisionShape3D::Box{.size = {3.4F, 1.0F, 6.4F}}), .position = {0.0F, 1.2F, 0.0F}};
        for (TrackedVehicle3D::Track* track : {&options.leftTrack, &options.rightTrack}) {
            const float side = track == &options.leftTrack ? -1.7F : 1.7F;
            for (const float z : {-2.4F, -1.2F, 0.0F, 1.2F, 2.4F}) {
                track->wheels.push_back(options.wheels.size());
                options.wheels.push_back({.position = {side, -0.5F, z}});
            }

            track->drivenWheel = track->wheels.back();
        }

        return options;
    }

    // A static ramp that rises toward negative z by the angle, whose surface passes through the origin.
    Body3D addRamp(PhysicsWorld3D& world, float angle) const {
        const math::Quat tilt = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, angle);
        const math::Vec3 normal = tilt.rotate({0.0F, 1.0F, 0.0F});
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {40.0F, 1.0F, 80.0F}}), .position = normal * -0.5F, .rotation = tilt, .friction = 1.0F});
    }

    // Drives a vehicle of 4000 kilograms up a ramp of the angle with the throttle open for five seconds, and returns how far up the ramp it went.
    template <typename Vehicle> [[nodiscard]] float climb(typename Vehicle::Options options, float angle) {
        PhysicsWorld3D world({}, backend);
        addRamp(world, angle);
        const math::Quat tilt = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, angle);
        options.mass = 4000.0F;
        options.position = tilt.rotate({0.0F, 1.2F, 0.0F});
        options.rotation = tilt;
        Vehicle vehicle(world, options);
        drive(world, vehicle, typename Vehicle::Input{.forward = 1.0F}, 300);
        const math::Vec3 uphill = tilt.rotate(math::Vec3::forward());
        return math::Vec3::dot(vehicle.getBody().getPosition() - options.position, uphill);
    }

    // Parks a vehicle on a ramp with an input that holds its brake and that the app sets again in every frame, and expects it to fall asleep and to roll down once the brake lets go.
    template <typename Vehicle> void expectParks(typename Vehicle::Options options, const typename Vehicle::Input& held) {
        constexpr float kAngle = 0.15F;
        PhysicsWorld3D world({}, backend);
        addRamp(world, kAngle);
        options.rotation = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, kAngle);
        options.position = options.rotation.rotate({0.0F, 1.2F, 0.0F});
        Vehicle vehicle(world, options);
        for (int step = 0; step < 300; ++step) {
            vehicle.setInput(held);
            world.step(kStep);
        }

        EXPECT_EQ(world.getStats().activeBodies, 0);
        const math::Vec3 parked = vehicle.getBody().getPosition();
        for (int step = 0; step < 120; ++step) {
            vehicle.setInput({});
            world.step(kStep);
        }

        EXPECT_GT(vehicle.getBody().getPosition().z, parked.z + 0.5F);
    }

    template <typename Vehicle, typename Input> static void drive(PhysicsWorld3D& world, Vehicle& vehicle, Input input, int steps) {
        vehicle.setInput(input);
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    // Rolls the car at rest on the floor by a steady torque around its forward axis for six seconds, with anti-roll bars of the stiffness, and returns the angle it settles at.
    [[nodiscard]] float roll(float barStiffness, float torque) {
        PhysicsWorld3D world({}, backend);
        addFloor(world);
        WheeledVehicle3D::Options options = car();
        for (WheeledVehicle3D::AntiRollBar& bar : options.antiRollBars) {
            bar.stiffness = barStiffness;
        }

        WheeledVehicle3D vehicle(world, options);
        for (int step = 0; step < 360; ++step) {
            vehicle.getBody().applyTorque({0.0F, 0.0F, torque});
            world.step(kStep);
        }

        const math::Vec3 right = vehicle.getBody().getRotation().rotate({1.0F, 0.0F, 0.0F});
        return std::asin(right.y);
    }

    template <typename Vehicle> [[nodiscard]] static float uprightness(const Vehicle& vehicle) {
        return vehicle.getBody().getRotation().rotate({0.0F, 1.0F, 0.0F}).y;
    }

    // Returns the message of the exception of the type that the call throws, or an empty text when it throws none.
    template <typename Error, typename Call> static std::string refusal(Call call) {
        try {
            call();
        } catch (const Error& error) {
            return error.what();
        }

        return {};
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
};

TEST_F(PhysicsVehicle3DTest, AcceleratesStraightAlongItsForwardDirectionAndShiftsUp) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    ASSERT_TRUE(vehicle.getWheel(0).contact);
    ASSERT_TRUE(vehicle.getWheel(0).ground);
    EXPECT_EQ(*vehicle.getWheel(0).ground, floor);

    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 420);
    const math::Vec3 velocity = vehicle.getBody().getLinearVelocity();
    EXPECT_GT(-velocity.z, 14.0F);
    EXPECT_LT(std::abs(vehicle.getBody().getPosition().x), 0.5F);
    EXPECT_GE(vehicle.getGear(), 2);
    EXPECT_GT(vehicle.getEngineRPM(), 1000.0F);
    EXPECT_GT(uprightness(vehicle), 0.98F);
}

TEST_F(PhysicsVehicle3DTest, BrakesToAStopWithoutTurningOrTipping) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 180);
    const float moving = vehicle.getBody().getLinearVelocity().getLength();
    ASSERT_GT(moving, 8.0F);

    drive(world, vehicle, WheeledVehicle3D::Input{.brake = 1.0F}, 240);
    EXPECT_LT(vehicle.getBody().getLinearVelocity().getLength(), 0.1F);
    EXPECT_LT(std::abs(vehicle.getBody().getPosition().x), 0.5F);
    EXPECT_GT(uprightness(vehicle), 0.98F);
}

// Brakes that ask the tires for less than they grip slow a car by their torque alone, over the distance that their force takes to stop the car and the turning of its wheels, while every wheel rolls with the ground until the car nearly stands. Brakes that ask for more lock the wheels, whose tires slide at their friction past the peak.
TEST_F(PhysicsVehicle3DTest, LocksItsWheelsOnlyUnderABrakeStrongerThanTheGripOfItsTires) {
    constexpr float kSpeed = 15.0F;
    constexpr float kTorque = 600.0F;
    WheeledVehicle3D::Options options = roadCar(Layout::Front);
    for (WheeledVehicle3D::Wheel& wheel : options.wheels) {
        wheel.maxBrakeTorque = kTorque;
    }

    // The inertia of a wheel of the backend in kilograms times square meters, which counts as mass at the rim.
    constexpr float kWheelInertia = 0.9F;
    const float radius = options.wheels[0].radius;
    const float force = 4.0F * kTorque / radius;
    const float mass = options.mass + 4.0F * kWheelInertia / (radius * radius);
    ASSERT_LT(force, options.mass * math::Math::kStandardGravity);
    const Stop rolling = brake<WheeledVehicle3D>(options, kSpeed, {.brake = 1.0F});
    EXPECT_NEAR(rolling.distance / (kSpeed * kSpeed * mass / (2.0F * force)), 1.0F, 0.05F);
    for (const Stop::Slip& slip : rolling.slips) {
        EXPECT_LT(slip.most, 0.06F);
    }

    for (WheeledVehicle3D::Wheel& wheel : options.wheels) {
        wheel.maxBrakeTorque = 4000.0F;
    }

    const Stop locked = brake<WheeledVehicle3D>(options, kSpeed, {.brake = 1.0F});
    EXPECT_NEAR(locked.distance / (kSpeed * kSpeed / (2.0F * math::Math::kStandardGravity)), 1.0F, 0.05F);
    for (const Stop::Slip& slip : locked.slips) {
        EXPECT_FLOAT_EQ(slip.least, 1.0F);
    }
}

// The hand brake locks the wheels it holds, while the others roll on.
TEST_F(PhysicsVehicle3DTest, LocksTheRearWheelsByTheHandBrake) {
    const Stop stop = brake<WheeledVehicle3D>(car(), 12.0F, {.handBrake = 1.0F});
    for (const std::size_t wheel : {0U, 1U}) {
        EXPECT_LT(stop.slips[wheel].most, 0.06F);
        EXPECT_FLOAT_EQ(stop.slips[wheel + 2].least, 1.0F);
    }
}

// The wheels of a motorcycle and the tracks of a tank roll with the ground under a brake that they grip against too, and a brake stronger than the tracks grip stops them.
TEST_F(PhysicsVehicle3DTest, RollsTheWheelsOfAMotorcycleAndTheTracksOfATankUnderTheirBrakes) {
    WheeledVehicle3D::Options bike = motorcycle();
    for (WheeledVehicle3D::Wheel& wheel : bike.wheels) {
        wheel.maxBrakeTorque = 120.0F;
    }

    for (const Stop::Slip& slip : brake<WheeledVehicle3D>(bike, 12.0F, {.brake = 1.0F}).slips) {
        EXPECT_LT(slip.most, 0.06F);
    }

    // The tracks grip the floor with the geometric mean of both frictions, 2, times the weight, and this brake asks them for half of that.
    TrackedVehicle3D::Options tracked = tank();
    const float grip = 2.0F * tracked.mass * math::Math::kStandardGravity;
    tracked.leftTrack.maxBrakeTorque = grip / 4.0F * tracked.wheels[tracked.leftTrack.drivenWheel].radius;
    tracked.rightTrack.maxBrakeTorque = tracked.leftTrack.maxBrakeTorque;
    const Stop rolling = brake<TrackedVehicle3D>(tracked, 8.0F, {.brake = 1.0F});
    const float radius = tracked.wheels[tracked.leftTrack.drivenWheel].radius;
    const float mass = tracked.mass + (tracked.leftTrack.inertia + tracked.rightTrack.inertia) / (radius * radius);
    EXPECT_NEAR(rolling.distance / (8.0F * 8.0F * mass / grip), 1.0F, 0.05F);
    for (const Stop::Slip& slip : rolling.slips) {
        EXPECT_LT(slip.most, 0.06F);
    }

    tracked.leftTrack.maxBrakeTorque = 1000000.0F;
    tracked.rightTrack.maxBrakeTorque = 1000000.0F;
    for (const Stop::Slip& slip : brake<TrackedVehicle3D>(tracked, 8.0F, {.brake = 1.0F}).slips) {
        EXPECT_FLOAT_EQ(slip.least, 1.0F);
    }
}

// An engine that asks the tires for less than they grip never spins a wheel, also without traction control. The clutch closes on an engine that already idles, so the first moment of the way counts only once the car rolls as fast as the idle turns its wheels.
TEST_F(PhysicsVehicle3DTest, SpeedsUpUnderTheGripOfItsTiresWithoutSpinningAWheel) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D::Options options = roadCar(Layout::All);
    options.tractionControl = 0.0F;
    WheeledVehicle3D vehicle(world, options);
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    const float idle = options.engine.minRPM * 2.0F * math::Math::kPi / 60.0F / (options.gearbox.gearRatios[0] * options.differentials[0].ratio) * options.wheels[0].radius;
    vehicle.setInput({.forward = 0.6F});
    float slip = 0.0F;
    for (int step = 0; step < 300; ++step) {
        world.step(kStep);
        for (std::size_t wheel = 0; -vehicle.getBody().getLinearVelocity().z > 1.1F * idle && wheel < 4; ++wheel) {
            slip = std::max(slip, vehicle.getWheel(wheel).longitudinalSlip);
        }
    }

    EXPECT_GT(-vehicle.getBody().getLinearVelocity().z, 12.0F);
    EXPECT_LT(slip, 0.06F);
}

// Steering right at a moderate speed turns the car clockwise as seen from above, while its anti-roll bars keep it upright.
TEST_F(PhysicsVehicle3DTest, CornersStablyWhereItSteers) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 0.5F}, 120);
    float lowest = 1.0F;
    float turned = 0.0F;
    vehicle.setInput({.forward = 0.5F, .right = 1.0F});
    for (int step = 0; step < 240; ++step) {
        world.step(kStep);
        lowest = std::min(lowest, uprightness(vehicle));
        turned += vehicle.getBody().getAngularVelocity().y * kStep;
    }

    EXPECT_GT(lowest, 0.9F);
    EXPECT_LT(turned, -1.0F);
}

// Nobody names the friction of a common street, which holds a car in a bend at 36 kilometers an hour.
TEST_F(PhysicsVehicle3DTest, CornersWithoutSkiddingOnAGroundWithTheDefaultFriction) {
    PhysicsWorld3D world({}, backend);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {1000.0F, 1.0F, 1000.0F}}), .position = {0.0F, -0.5F, 0.0F}});
    WheeledVehicle3D vehicle(world, roadCar(Layout::Front));
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    vehicle.setInput({.forward = 0.5F});
    for (int step = 0; step < 900 && vehicle.getBody().getLinearVelocity().getLength() < 10.0F; ++step) {
        world.step(kStep);
    }

    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 0.1F, .right = 0.3F}, 60);
    float along = 0.0F;
    float across = 0.0F;
    for (int step = 0; step < 180; ++step) {
        world.step(kStep);
        for (std::size_t wheel = 0; wheel < 4; ++wheel) {
            along = std::max(along, vehicle.getWheel(wheel).longitudinalSlip);
            across = std::max(across, vehicle.getWheel(wheel).lateralSlip);
        }
    }

    // A road tire grips the most at a slip ratio of 0.06 and a slip angle of 0.05 radians, and slides beyond them.
    EXPECT_LT(along, 0.06F);
    EXPECT_LT(across, 0.05F);
    EXPECT_GT(std::abs(vehicle.getBody().getAngularVelocity().y), 0.3F);
}

// Two bars across the track of 1.8 meters resist a roll with twice their stiffness times the square of the track on top of the springs. The roll stiffness is the slope of the torque over the angle between two torques, so whatever holds the first small roll of the chassis cancels, and the slope that the bars add tells the stiffness they hold.
TEST_F(PhysicsVehicle3DTest, HoldsTheRollWithTheStiffnessOfItsAntiRollBars) {
    constexpr float kLight = 2000.0F;
    constexpr float kHeavy = 4000.0F;
    constexpr float kTrack = 1.8F;
    const auto rollStiffness = [this](float barStiffness) { return (kHeavy - kLight) / (roll(barStiffness, kHeavy) - roll(barStiffness, kLight)); };
    const float bare = rollStiffness(0.0F);
    ASSERT_GT(bare, 0.0F);
    for (const float stiffness : {2000.0F, 20000.0F}) {
        const float held = (rollStiffness(stiffness) - bare) / (2.0F * kTrack * kTrack);
        EXPECT_NEAR(held, stiffness, stiffness * 0.1F);
    }
}

// At rest the steered wheels turn toward a full right at the steering speed, 1.5 radians a second over a lock of 0.5 radians, so they reach the half of the lock in ten steps, the whole lock in twenty and come back the same way, within the lock that the last motion of the chassis as it settles leaves.
TEST_F(PhysicsVehicle3DTest, TurnsItsWheelsTowardTheSteeringAtTheSteeringSpeed) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    ASSERT_FLOAT_EQ(vehicle.getSteering(), 0.0F);

    drive(world, vehicle, WheeledVehicle3D::Input{.right = 1.0F}, 10);
    EXPECT_NEAR(vehicle.getSteering(), 0.5F, 1.0e-3F);
    EXPECT_NEAR(std::abs(vehicle.getWheel(0).steerAngle), 0.25F, 1.0e-3F);

    drive(world, vehicle, WheeledVehicle3D::Input{.right = 1.0F}, 10);
    EXPECT_NEAR(vehicle.getSteering(), 1.0F, 1.0e-3F);
    EXPECT_NEAR(std::abs(vehicle.getWheel(0).steerAngle), 0.5F, 1.0e-3F);

    drive(world, vehicle, WheeledVehicle3D::Input{}, 5);
    EXPECT_NEAR(vehicle.getSteering(), 0.75F, 1.0e-3F);
    EXPECT_FLOAT_EQ(vehicle.getInput().right, 0.0F);
}

// A full right at speed turns the wheels only as far as the lock of that speed, which shrinks from the whole lock at rest to the high speed lock at the high speed.
TEST_F(PhysicsVehicle3DTest, NarrowsItsLockAsItGoesFaster) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D::Options options = car();
    options.highSpeed = 10.0F;
    options.highSpeedLock = 0.3F;
    WheeledVehicle3D vehicle(world, options);
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 420);
    ASSERT_GT(vehicle.getBody().getLinearVelocity().getLength(), 12.0F);

    drive(world, vehicle, WheeledVehicle3D::Input{.right = 1.0F}, 30);
    const float speed = vehicle.getBody().getLinearVelocity().getLength();
    const float lock = 1.0F - 0.7F * std::min(speed / 10.0F, 1.0F);
    EXPECT_NEAR(vehicle.getSteering(), lock, 0.05F);
    EXPECT_LT(vehicle.getSteering(), 0.6F);
}

// A car at full throttle that a person steers to a full lock on flat ground at every speed it reaches stays on its wheels: the eased steering and the lock that narrows with the speed keep it from rolling, so only a ramp or a hit tips it.
TEST_F(PhysicsVehicle3DTest, StaysOnItsWheelsAtFullThrottleAndAFullLock) {
    for (const int straight : {60, 180, 420}) {
        PhysicsWorld3D world({}, backend);
        addFloor(world);
        WheeledVehicle3D vehicle(world, car());
        drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
        drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, straight);
        float lowest = 1.0F;
        for (const float right : {1.0F, -1.0F}) {
            vehicle.setInput({.forward = 1.0F, .right = right});
            for (int step = 0; step < 180; ++step) {
                world.step(kStep);
                lowest = std::min(lowest, uprightness(vehicle));
            }
        }

        SCOPED_TRACE(straight);
        EXPECT_GT(lowest, 0.8F);
    }
}

TEST_F(PhysicsVehicle3DTest, HoldsAFullLockWithFrontAndAllWheelDrive) {
    for (const Layout layout : {Layout::Front, Layout::All}) {
        for (const float speed : {8.0F, 14.0F}) {
            for (const float throttle : {0.5F, 1.0F}) {
                const Turn turn = turnHard(roadCar(layout), speed, throttle);
                SCOPED_TRACE(testing::Message() << (layout == Layout::All ? "All" : "Front") << " wheel drive, " << speed << " meters per second, throttle " << throttle);
                EXPECT_GT(turn.lowest, 0.9F);
                EXPECT_LT(turn.slide, 0.3F);
                EXPECT_LT(turn.turned, -1.0F);
            }
        }
    }
}

// Without traction control the power takes its share of the grip of the rear tires, so a car whose rear wheels drive turns tighter under the throttle than one whose front wheels drive. In every gear it holds its full lock up to the throttle that the inside rear wheel still grips against, swings its rear out only once the full throttle spins its rear wheels, and never rolls over.
TEST_F(PhysicsVehicle3DTest, HoldsAFullLockWithRearWheelDriveUntilTheFullThrottleSwingsItsRearOut) {
    WheeledVehicle3D::Options options = roadCar(Layout::Rear);
    WheeledVehicle3D::Options pulled = roadCar(Layout::Front);
    options.tractionControl = 0.0F;
    pulled.tractionControl = 0.0F;
    const Turn front = turnHard(pulled, 8.0F, 0.5F);
    const Turn rear = turnHard(options, 8.0F, 0.5F);
    EXPECT_LT(rear.turned, front.turned);

    for (const float speed : {8.0F, 14.0F}) {
        for (const int gear : {1, 2, 3}) {
            for (const float share : {0.0F, 1.0F}) {
                const float throttle = rearThrottle(options, gear, share);
                const Turn turn = turnHard(options, speed, throttle, gear);
                SCOPED_TRACE(testing::Message() << speed << " meters per second, gear " << gear << ", throttle " << throttle);
                EXPECT_GT(turn.lowest, 0.9F);
                EXPECT_LT(turn.slide, 0.3F);
                EXPECT_LT(turn.turned, -1.0F);
            }
        }
    }

    const Turn power = turnHard(options, 8.0F, 1.0F);
    EXPECT_GT(power.lowest, 0.9F);
    EXPECT_GT(power.slide, 1.0F);
}

// Without traction control, rear tires that grip more across the wheel than the front ones, as a road car takes them, keep the rear of a car whose rear wheels drive within the lock of its front wheels, which can still catch it, under a throttle past the grip of its inside rear wheel, where the same car on the same tires all around swings its rear out past that lock.
TEST_F(PhysicsVehicle3DTest, HoldsTheRearOfARearWheelDriveCarOnRearTiresThatGripMore) {
    const std::vector<math::Vec2> rearTire{{0.0F, 0.0F}, {0.05F, 1.4F}, {0.35F, 1.2F}};
    WheeledVehicle3D::Options options = roadCar(Layout::Rear);
    WheeledVehicle3D::Options gripping = roadCar(Layout::Rear, rearTire);
    options.tractionControl = 0.0F;
    gripping.tractionControl = 0.0F;
    const float lock = options.wheels[0].maxSteerAngle;
    const float throttle = rearThrottle(options, 2, 1.4F);
    for (const float speed : {8.0F, 14.0F}) {
        const Turn plain = turnHard(options, speed, throttle, 2);
        const Turn gripped = turnHard(gripping, speed, throttle, 2);
        SCOPED_TRACE(testing::Message() << speed << " meters per second");
        EXPECT_GT(plain.slide, lock);
        EXPECT_GT(gripped.lowest, 0.9F);
        EXPECT_LT(gripped.slide, lock);
        EXPECT_LT(gripped.turned, -1.0F);
    }
}

// A keyboard knows only the full throttle and none, so a car of the defaults takes a corner with the throttle held or let go without its rear breaking away, whichever wheels drive, and leaves the corner about where it steered.
TEST_F(PhysicsVehicle3DTest, TurnsACornerOnAKeyboardWithoutSliding) {
    for (const Layout layout : {Layout::Front, Layout::Rear, Layout::All}) {
        for (const float speed : {8.0F, 14.0F}) {
            for (const bool held : {true, false}) {
                const Turn corner = turnCorner(plainCar(layout), speed, held);
                SCOPED_TRACE(testing::Message() << "Layout " << static_cast<int>(layout) << ", " << speed << " meters per second, throttle " << (held ? "held" : "let go"));
                EXPECT_LT(corner.slide, 0.3F);
                EXPECT_GT(corner.lowest, 0.9F);
                EXPECT_NEAR(corner.turned, -math::Math::kPi / 2.0F, 0.35F);
            }
        }
    }
}

// An app that wants its cars to drift turns the traction control off, and the held throttle then swings the rear of a car whose rear wheels drive all the way around.
TEST_F(PhysicsVehicle3DTest, SwingsItsRearOutUnderAHeldThrottleWithoutTractionControl) {
    WheeledVehicle3D::Options options = plainCar(Layout::Rear);
    options.tractionControl = 0.0F;
    for (const float speed : {8.0F, 14.0F}) {
        EXPECT_GT(turnCorner(options, speed, true).slide, 1.5F) << speed;
    }
}

// On a straight road the traction control gives the power all that the driven tires grip: the friction of the tires times the weight on their axle, which grows by what the push moves to the rear, over the mass with the turning of the wheels that roll along.
TEST_F(PhysicsVehicle3DTest, SpeedsUpWithTheWholeGripOfItsTiresUnderTractionControl) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D::Options options = roadCar(Layout::Rear);
    WheeledVehicle3D vehicle(world, options);
    vehicle.getBody().setLinearDamping(0.0F);
    drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 30);
    const float before = vehicle.getBody().getLinearVelocity().getLength();
    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 60);

    constexpr float kWheelInertia = 0.9F;
    const float friction = std::sqrt(options.wheels[2].longitudinalFriction[1].y);
    const float lean = 0.47F / (options.wheels[2].position.z - options.wheels[0].position.z);
    const float rolling = 1.0F + 2.0F * kWheelInertia / (options.wheels[0].radius * options.wheels[0].radius * options.mass);
    const float grip = friction * math::Math::kStandardGravity * 0.5F / (rolling - friction * lean);
    EXPECT_GT(vehicle.getBody().getLinearVelocity().getLength() - before, 0.95F * grip);
}

// A driven wheel on ice or over a hole takes no push from the one beside it, which drives the car on by all that its tire grips under a quarter of the weight.
TEST_F(PhysicsVehicle3DTest, KeepsPushingWithADrivenWheelOnIceOrInTheAir) {
    WheeledVehicle3D::Options options = roadCar(Layout::Rear);
    const float friction = std::sqrt(options.wheels[3].longitudinalFriction[1].y);
    const float push = friction * math::Math::kStandardGravity / 4.0F;
    const auto addHalf = [this](PhysicsWorld3D& world, float side, float ground) { world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {50.0F, 1.0F, 400.0F}}), .position = {side * 25.0F, -0.5F, 0.0F}, .friction = ground}); };
    PhysicsWorld3D icy({}, backend);
    addHalf(icy, -1.0F, 0.02F);
    addHalf(icy, 1.0F, 1.0F);
    WheeledVehicle3D slipping(icy, options);
    drive(icy, slipping, WheeledVehicle3D::Input{}, 60);
    drive(icy, slipping, WheeledVehicle3D::Input{.forward = 1.0F}, 30);
    const float started = slipping.getBody().getLinearVelocity().getLength();
    drive(icy, slipping, WheeledVehicle3D::Input{.forward = 1.0F}, 60);
    EXPECT_GT(slipping.getBody().getLinearVelocity().getLength() - started, 0.9F * push);

    PhysicsWorld3D holed({}, backend);
    addHalf(holed, 1.0F, 1.0F);
    holed.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {1.6F, 1.0F, 2.0F}}), .position = {-0.8F, -0.5F, -1.35F}, .friction = 1.0F});
    WheeledVehicle3D hanging(holed, options);
    drive(holed, hanging, WheeledVehicle3D::Input{}, 60);
    ASSERT_FALSE(hanging.getWheel(2).contact);
    drive(holed, hanging, WheeledVehicle3D::Input{.forward = 1.0F}, 30);
    EXPECT_GT(-hanging.getBody().getLinearVelocity().z, 1.0F);
}

// A car starts on a hill of 20 degrees at the full throttle. The front wheels carry less of the weight on a hill, so they pull it up only on a ground that grips more than a common floor.
TEST_F(PhysicsVehicle3DTest, StartsOnAHillUnderTractionControl) {
    const math::Quat tilt = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, math::Math::kPi / 9.0F);
    const math::Vec3 up = tilt.rotate({0.0F, 1.0F, 0.0F});
    for (const Layout layout : {Layout::Front, Layout::Rear, Layout::All}) {
        PhysicsWorld3D world({}, backend);
        Body3D hill = world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {40.0F, 1.0F, 400.0F}}), .position = up * -0.5F, .rotation = tilt});
        if (layout == Layout::Front) {
            hill.setFriction(1.0F);
        }

        WheeledVehicle3D::Options options = plainCar(layout);
        options.position = up;
        options.rotation = tilt;
        WheeledVehicle3D vehicle(world, options);
        drive(world, vehicle, WheeledVehicle3D::Input{.brake = 1.0F}, 60);
        const math::Vec3 parked = vehicle.getBody().getPosition();
        drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 180);
        EXPECT_GT(math::Vec3::dot(vehicle.getBody().getPosition() - parked, tilt.rotate(math::Vec3::forward())), 0.5F) << static_cast<int>(layout);
    }
}

// While no tire reaches its grip the traction control changes nothing, so an app that measures out the throttle by itself and a car on a ground that grips well drive to the same place with it and without it.
TEST_F(PhysicsVehicle3DTest, LeavesTheDriveAloneWhileNoTireSlips) {
    for (const WheeledVehicle3D::Input& input : {WheeledVehicle3D::Input{.forward = 0.15F, .right = 0.3F}, WheeledVehicle3D::Input{.forward = 0.3F, .right = 0.3F}, WheeledVehicle3D::Input{.forward = 1.0F}}) {
        std::array<math::Vec3, 2> ends;
        for (const std::size_t help : {0U, 1U}) {
            PhysicsWorld3D world({}, backend);
            world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {400.0F, 1.0F, 400.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 3.0F});
            WheeledVehicle3D::Options options = plainCar(Layout::Rear);
            options.tractionControl = static_cast<float>(help);
            WheeledVehicle3D vehicle(world, options);
            drive(world, vehicle, WheeledVehicle3D::Input{}, 60);
            drive(world, vehicle, input, 180);
            ends[help] = vehicle.getBody().getPosition();
        }

        EXPECT_GT(ends[0].getLength(), 5.0F);
        EXPECT_LT((ends[1] - ends[0]).getLength(), 1.0e-3F) << input.forward;
    }
}

TEST_F(PhysicsVehicle3DTest, RidesAMotorcycleUprightAndLeansIntoItsTurns) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D bike(world, motorcycle());
    drive(world, bike, WheeledVehicle3D::Input{}, 60);
    drive(world, bike, WheeledVehicle3D::Input{.forward = 0.6F}, 180);
    EXPECT_GT(uprightness(bike), 0.98F);
    EXPECT_GT(-bike.getBody().getLinearVelocity().z, 4.0F);

    drive(world, bike, WheeledVehicle3D::Input{.forward = 0.6F, .right = 0.5F}, 60);
    const math::Vec3 side = bike.getBody().getRotation().rotate({1.0F, 0.0F, 0.0F});
    EXPECT_LT(side.y, -0.05F);
    EXPECT_GT(uprightness(bike), 0.7F);
}

// Two differentials whose shares of the engine add up to 1 only within a rounding drive all four wheels.
// The car falls, since a wheel in the air turns by the engine alone, while one on the ground also rolls along when nothing drives it.
TEST_F(PhysicsVehicle3DTest, DrivesAllFourWheelsThroughDifferentialsThatShareTheEngine) {
    PhysicsWorld3D world({}, backend);
    WheeledVehicle3D::Options options = car();
    options.differentials = {{.leftWheel = 0, .rightWheel = 1, .engineTorqueRatio = 1.0F / 3.0F}, {.leftWheel = 2, .rightWheel = 3, .engineTorqueRatio = 2.0F / 3.0F}};
    WheeledVehicle3D vehicle(world, options);
    drive(world, vehicle, WheeledVehicle3D::Input{.forward = 1.0F}, 60);

    for (std::size_t wheel = 0; wheel < options.wheels.size(); ++wheel) {
        EXPECT_GT(std::abs(vehicle.getWheel(wheel).angularVelocity), 30.0F) << wheel;
    }
}

TEST_F(PhysicsVehicle3DTest, RefusesOptionsWithSentencesThatNameThemAndOwnsItsChassis) {
    PhysicsWorld3D world({}, backend);
    WheeledVehicle3D::Options bare = car();
    bare.wheels.clear();
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, bare)); }), "A 3D vehicle needs at least one wheel.");
    WheeledVehicle3D::Options stray = car();
    stray.differentials.push_back({.leftWheel = 4, .rightWheel = 5});
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, stray)); }), "The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.");
    // The checks keep every rule that the backend holds a vehicle to, so a vehicle that passes them never breaks one in a step.
    const std::string differentials = "A 3D vehicle needs at least one differential, each with a \"ratio\" above zero, a \"leftRightSplit\" from 0 to 1, a \"limitedSlipRatio\" above 1 and an \"engineTorqueRatio\" of zero or more, and the \"engineTorqueRatio\" values of its differentials, their shares of the engine, must add up to 1.";
    WheeledVehicle3D::Options coasting = car();
    coasting.differentials.clear();
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, coasting)); }), differentials);
    WheeledVehicle3D::Options doubled = car();
    doubled.differentials.push_back({.leftWheel = 2, .rightWheel = 3});
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, doubled)); }), differentials);
    WheeledVehicle3D::Options locked = car();
    locked.differentials.front().limitedSlipRatio = 1.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, locked)); }), differentials);
    WheeledVehicle3D::Options overturned = car();
    overturned.wheels.front().maxSteerAngle = 2.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, overturned)); }), "The \"maxBrakeTorque\" and \"maxHandBrakeTorque\" of the wheels of a 3D vehicle must be finite numbers of zero or more, and their \"maxSteerAngle\" an angle from 0 to a quarter turn, in radians.");
    WheeledVehicle3D::Options rigid = car();
    rigid.wheels.front().suspensionFrequency = 0.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, rigid)); }), "The wheels of a 3D vehicle need finite positions, directions that are not zero, an \"up\" and a \"forward\" that do not lie along one line, a radius and a \"suspensionFrequency\" above zero, a \"suspensionMaxLength\" of at least the \"suspensionMinLength\" and sizes and a \"suspensionDamping\" of zero or more.");
    WheeledVehicle3D::Options flat = car();
    flat.up = {0.0F, 0.0F, 1.0F};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, flat)); }), "The \"up\" and \"forward\" directions of a 3D vehicle must be vectors of length one that do not lie along one line.");
    WheeledVehicle3D::Options slipping = car();
    slipping.gearbox.clutchStrength = 0.0F;
    EXPECT_FALSE(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, slipping)); }).empty());
    WheeledVehicle3D::Options limp = car();
    limp.antiRollBars.front().stiffness = -1.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, limp)); }), "The anti-roll bars of a 3D vehicle need a \"stiffness\" of zero or more.");
    WheeledVehicle3D::Options sluggish = car();
    sluggish.steeringSpeed = 0.0F;
    const std::string steering = "The \"steeringSpeed\" and \"highSpeed\" of a 3D vehicle must be finite numbers above zero, and its \"highSpeedLock\" a share from 0 to 1.";
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, sluggish)); }), steering);
    WheeledVehicle3D::Options wide = car();
    wide.highSpeedLock = 1.5F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, wide)); }), steering);
    WheeledVehicle3D::Options doubtful = car();
    doubtful.tractionControl = -0.5F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, doubtful)); }), "The \"tractionControl\" of a 3D vehicle must be a share from 0, off, to 1, whole.");
    WheeledVehicle3D::Options twisted = car();
    twisted.antiRollBars.front().rightWheel = twisted.antiRollBars.front().leftWheel;
    EXPECT_FALSE(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, twisted)); }).empty());
    WheeledVehicle3D::Options tumbling = car();
    tumbling.maxPitchRollAngle = 4.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, tumbling)); }), "The \"maxPitchRollAngle\" of a 3D vehicle must be an angle from 0 to half a turn, in radians, where half a turn is no limit.");
    WheeledVehicle3D::Options quad = car();
    quad.lean = WheeledVehicle3D::Lean{};
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, quad)); }), "A 3D motorcycle needs two wheels, the front wheel first.");
    WheeledVehicle3D::Options falling = motorcycle();
    falling.lean->maxAngle = std::numeric_limits<float>::quiet_NaN();
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(WheeledVehicle3D(world, falling)); }), "The \"lean\" of a 3D motorcycle needs a \"maxAngle\" from 0 to a quarter turn, in radians, and a \"springConstant\" and a \"springDamping\" of zero or more.");

    auto vehicle = std::make_unique<WheeledVehicle3D>(world, car());
    EXPECT_EQ(refusal<std::invalid_argument>([&] { vehicle->setInput({.forward = 2.0F}); }), "The \"forward\" and \"right\" inputs of a 3D vehicle go from -1 to 1, and its \"brake\" and \"handBrake\" from 0 to 1.");
    EXPECT_EQ(refusal<std::invalid_argument>([&] { vehicle->setGear(9); }), "The gearbox of the 3D vehicle has no such gear.");
    Body3D chassis = vehicle->getBody();
    EXPECT_EQ(refusal<std::logic_error>([&] { chassis.remove(); }), "The body of a 3D vehicle belongs to the vehicle. Change it through the vehicle.");
    EXPECT_EQ(world.getStats().bodies, 1);
    vehicle.reset();
    EXPECT_FALSE(chassis.isValid());
    EXPECT_EQ(world.getStats().bodies, 0);
}

TEST_F(PhysicsVehicle3DTest, DrivesATrackedVehicleStraightAndShiftsUp) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    TrackedVehicle3D vehicle(world, tank());
    drive(world, vehicle, TrackedVehicle3D::Input{}, 60);
    ASSERT_TRUE(vehicle.getWheel(2).contact);
    ASSERT_TRUE(vehicle.getWheel(2).ground);
    EXPECT_EQ(*vehicle.getWheel(2).ground, floor);

    drive(world, vehicle, TrackedVehicle3D::Input{.forward = 1.0F}, 360);
    EXPECT_GT(-vehicle.getBody().getLinearVelocity().z, 4.0F);
    EXPECT_LT(std::abs(vehicle.getBody().getPosition().x), 0.5F);
    EXPECT_GE(vehicle.getGear(), 2);
    EXPECT_GT(vehicle.getWheel(0).angularVelocity, 0.0F);
    EXPECT_GT(uprightness(vehicle), 0.98F);
}

// Running the left track forward and the right track backward turns the tank clockwise as seen from above, where it stands, also a heavy one that is long for the width between its tracks, from the ground of a street to one that grips as rubber does.
TEST_F(PhysicsVehicle3DTest, TurnsATrackedVehicleOnTheSpotWhenItsTracksRunOppositeWays) {
    TrackedVehicle3D::Options heavy = tank();
    heavy.mass = 12000.0F;
    heavy.engine.maxTorque = 1500.0F;
    for (TrackedVehicle3D::Wheel& wheel : heavy.wheels) {
        wheel.position = {wheel.position.x * 0.85F, -0.3F, wheel.position.z};
        wheel.radius = 0.4F;
        wheel.suspensionMinLength = 0.2F;
        wheel.suspensionMaxLength = 0.4F;
    }

    struct Case {
        TrackedVehicle3D::Options options;
        float ground = 0.0F;
    };
    for (const auto& [options, ground] : {Case{tank(), Body3D::kDefaultFriction}, Case{tank(), 1.0F}, Case{heavy, Body3D::kDefaultFriction}, Case{heavy, 1.0F}}) {
        SCOPED_TRACE(std::format("{} kg on a ground of {}", options.mass, ground));
        PhysicsWorld3D world({}, backend);
        addFloor(world).setFriction(ground);
        TrackedVehicle3D vehicle(world, options);
        drive(world, vehicle, TrackedVehicle3D::Input{}, 60);
        const math::Vec3 start = vehicle.getBody().getPosition();
        float turned = 0.0F;
        vehicle.setInput({.forward = 1.0F, .leftRatio = 1.0F, .rightRatio = -1.0F});
        for (int step = 0; step < 240; ++step) {
            world.step(kStep);
            turned += vehicle.getBody().getAngularVelocity().y * kStep;
        }

        const math::Vec3 moved = vehicle.getBody().getPosition() - start;
        const math::Vec3 sideways{moved.x, 0.0F, moved.z};
        EXPECT_LT(turned, -4.0F);
        EXPECT_LT(sideways.getLength(), 1.0F);
        EXPECT_GT(uprightness(vehicle), 0.98F);
    }
}

// A tank at its top speed that slows one track and then runs it backward turns hard on the friction of its tracks, sliding across the ground instead of rolling over.
TEST_F(PhysicsVehicle3DTest, TurnsATrackedVehicleHardAtSpeedWithoutRolling) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    TrackedVehicle3D vehicle(world, tank());
    drive(world, vehicle, TrackedVehicle3D::Input{}, 60);
    drive(world, vehicle, TrackedVehicle3D::Input{.forward = 1.0F}, 600);
    ASSERT_GT(vehicle.getBody().getLinearVelocity().getLength(), 4.0F);

    vehicle.setInput({.forward = 1.0F, .leftRatio = 1.0F, .rightRatio = 0.2F});
    const Turn slowed = follow(world, vehicle, 180);
    vehicle.setInput({.forward = 1.0F, .leftRatio = 1.0F, .rightRatio = -1.0F});
    const Turn reversed = follow(world, vehicle, 180);
    EXPECT_GT(std::min(slowed.lowest, reversed.lowest), 0.95F);
    EXPECT_LT(slowed.turned + reversed.turned, -1.5F);
}

// A ramp of 30 degrees takes more than the engine of the car gives its wheels, while the tank grips it with its tracks and climbs.
TEST_F(PhysicsVehicle3DTest, ClimbsASlopeOnTracksThatACarOfTheSameMassCannot) {
    const float angle = 30.0F * math::Math::kPi / 180.0F;
    EXPECT_GT(climb<TrackedVehicle3D>(tank(), angle), 3.0F);
    EXPECT_LT(climb<WheeledVehicle3D>(car(), angle), 0.5F);
}

TEST_F(PhysicsVehicle3DTest, RefusesTracksWithSentencesThatNameThem) {
    PhysicsWorld3D world({}, backend);
    TrackedVehicle3D::Options stray = tank();
    stray.leftTrack.wheels.pop_back();
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(TrackedVehicle3D(world, stray)); }), "Each track of a 3D tracked vehicle needs its wheels, by their places in the list of wheels, with its \"drivenWheel\" among them.");
    TrackedVehicle3D::Options shared = tank();
    shared.rightTrack.wheels.push_back(0);
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(TrackedVehicle3D(world, shared)); }), "Every wheel of a 3D tracked vehicle belongs to exactly one of its tracks.");
    TrackedVehicle3D::Options heavy = tank();
    heavy.leftTrack.differentialRatio = 0.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(TrackedVehicle3D(world, heavy)); }), "The tracks of a 3D tracked vehicle need an \"inertia\" and a \"differentialRatio\" above zero and an \"angularDamping\" and a \"maxBrakeTorque\" of zero or more.");
    TrackedVehicle3D::Options stalling = tank();
    stalling.gearbox.shiftUpRPM = 5000.0F;
    EXPECT_EQ(refusal<std::invalid_argument>([&] { static_cast<void>(TrackedVehicle3D(world, stalling)); }), "The gearbox of a 3D vehicle needs times of zero or more, a \"clutchStrength\" above zero and a \"shiftDownRPM\" above zero and below its \"shiftUpRPM\", which an automatic gearbox keeps below the \"maxRPM\" of the engine.");

    TrackedVehicle3D vehicle(world, tank());
    EXPECT_EQ(refusal<std::invalid_argument>([&] { vehicle.setInput({.forward = 1.0F, .leftRatio = 0.0F}); }), "The \"forward\" input of a 3D tracked vehicle goes from -1 to 1, its \"leftRatio\" and \"rightRatio\" from -1 to 1 without 0, and its \"brake\" from 0 to 1.");
    EXPECT_EQ(world.getStats().bodies, 1);
    vehicle.remove();
    EXPECT_EQ(world.getStats().bodies, 0);
}

// A parked vehicle costs nothing while the app goes on telling it to hold its brake or its steering, and it feels a brake that lets go of it on a slope.
TEST_F(PhysicsVehicle3DTest, SleepsParkedUnderTheSameInputAndRollsOnceItsBrakeLetsGo) {
    expectParks<WheeledVehicle3D>(car(), {.handBrake = 1.0F});
    expectParks<WheeledVehicle3D>(car(), {.right = 1.0F, .brake = 1.0F});
    expectParks<TrackedVehicle3D>(tank(), {.brake = 1.0F});
}

// The chassis of a parked car touches nothing, since its wheels alone hold it, so the car must notice by itself that its ground went.
TEST_F(PhysicsVehicle3DTest, FallsWhenTheGroundUnderAParkedCarGoesOrTheCarStopsMeetingIt) {
    for (const bool filtered : {false, true}) {
        PhysicsWorld3D world({}, backend);
        Body3D floor = addFloor(world);
        WheeledVehicle3D vehicle(world, car());
        Body3D chassis = vehicle.getBody();
        for (int step = 0; step < 900 && chassis.isAwake(); ++step) {
            world.step(kStep);
        }

        ASSERT_FALSE(chassis.isAwake());
        const float parked = chassis.getPosition().y;
        if (filtered) {
            chassis.setFilter({.mask = 0});
        } else {
            floor.setPosition({0.0F, -10.0F, 0.0F});
        }

        drive(world, vehicle, WheeledVehicle3D::Input{}, 30);
        EXPECT_LT(chassis.getPosition().y, parked - 0.5F) << "Filtered " << filtered << ".";
    }
}

TEST_F(PhysicsVehicle3DTest, MovesThePointsWhereItsWheelsMeetTheGroundWithTheOrigin) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const WheeledVehicle3D vehicle(world, car());
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
    }

    ASSERT_TRUE(vehicle.getWheel(0).contact);
    const math::Vec3 before = vehicle.getWheel(0).contactPoint;
    world.shiftOrigin({200.0F, 0.0F, 100.0F});
    const math::Vec3 after = vehicle.getWheel(0).contactPoint;
    EXPECT_NEAR(after.x, before.x - 200.0F, 1.0e-3F);
    EXPECT_NEAR(after.z, before.z - 100.0F, 1.0e-3F);
}

// The vehicles and characters of a world let go of their part of the simulation when the world ends, so a helper that outlives the end of its world turns invalid instead of reaching into a simulation that is gone.
TEST_F(PhysicsVehicle3DTest, LetsGoOfItsVehiclesAndCharactersWhenTheWorldEnds) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    WheeledVehicle3D vehicle(world, car());
    TrackedVehicle3D tracked(world, tank());
    Character3D character(world, {.shape = make(CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F}), .position = {10.0F, 1.0F, 0.0F}});
    RigidCharacter3D rigid(world, {.shape = make(CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F}), .position = {-10.0F, 1.0F, 0.0F}});
    world.step(kStep);
    EXPECT_EQ(world.getStats().bodies, 5);

    world.destroy();
    EXPECT_FALSE(vehicle.isValid());
    EXPECT_FALSE(tracked.isValid());
    EXPECT_FALSE(rigid.isValid());
    EXPECT_FALSE(character.isValid());
    EXPECT_THROW(static_cast<void>(vehicle.getEngineRPM()), std::logic_error);
    vehicle.remove();
    tracked.remove();
    character.remove();
    rigid.remove();
}

} // namespace haylen::physics3d
