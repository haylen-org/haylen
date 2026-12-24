#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <utility>

#include "RacerPlugin.h"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics3d {

// Plugins of every language add and drive the vehicles of the app through `haylen.physics3d.Vehicles3D`, over a floor whose top is at zero.
class ContractVehicles3DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = physics().getWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes3d::NodeTree3D>();
        static_cast<void>(world->addBody({.type = Body3D::Type::Static, .shape = makeBox({400.0F, 1.0F, 400.0F}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F}));
        racerObject = app.engine().findObject(core::Names::intern(TEST_RACER_SERVICE));
    }

    [[nodiscard]] Physics3DPlugin& physics() {
        return app.engine().getService<Physics3DPlugin>();
    }

    [[nodiscard]] const TestRacerTable& racer() const {
        return *static_cast<const TestRacerTable*>(racerObject.table);
    }

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> makeBox(math::Vec3 size) const {
        return world->getBackend().createShape({.geometry = CollisionShape3D::Box{.size = size}});
    }

    // Makes the car of the C++ code of the app at a place, which faces negative z and drives its front wheels.
    [[nodiscard]] std::shared_ptr<WheeledVehicle3D> makeCar(math::Vec3 place) const {
        WheeledVehicle3D::Options options{.shape = makeBox({1.8F, 0.6F, 4.0F}), .position = place};
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            options.wheels.push_back({.position = position});
        }

        options.differentials.emplace_back();
        return std::make_shared<WheeledVehicle3D>(*world, std::move(options));
    }

    // Makes the car of a node at a place, whose component builds it in the next frame.
    [[nodiscard]] nodes3d::Node3D addCar(math::Vec3 place) {
        const nodes3d::Node3D car = tree->add({.name = "car", .position = place});
        static_cast<void>(car.addComponent(physics().getVehicleType()));
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            static_cast<void>(car.add({.position = position}).addComponent(physics().getVehicleWheelType(), {{"driven", position.z > 0.0F}}));
        }

        return car;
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

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-racer", .entry = &haylen_plugin_c_racer}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld3D> world;
    std::shared_ptr<nodes3d::NodeTree3D> tree;
    HaylenObject racerObject{};
};

// The plugin gives the throttle to its own car, to a car of the C++ code of the app and to the car of a node, which all drive off, and only its own car leaves with it.
TEST_F(ContractVehicles3DTest, APluginDrivesItsCarAndThoseOfTheApp) {
    const std::shared_ptr<WheeledVehicle3D> car = makeCar({10.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = addCar({-10.0F, 1.0F, 0.0F});
    const auto bodies = world->getStats().bodies + 1;
    ASSERT_EQ(racer().enter(racerObject.self, tree->getKey(), {0.0F, 1.0F, 0.0F}, nullptr), HAYLEN_RESULT_OK);
    run(60);
    EXPECT_EQ(world->getStats().bodies, bodies + 1);

    std::uint32_t driven = 0;
    ASSERT_EQ(racer().race(racerObject.self, tree->getKey(), 1.0F, &driven, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(driven, 3U);
    run(180);
    EXPECT_LT(car->getBody().getPosition().z, -10.0F);
    EXPECT_LT(node.getWorldPosition().z, -10.0F);
    const auto vehicles = app.engine().getClient<Vehicles3DClient>();
    const Vehicles3DClient::VehicleOfWorld ofNode = vehicles.findOfNode(tree->getKey(), node.getKey());
    EXPECT_FLOAT_EQ(vehicles.getInput(ofNode.world, ofNode.vehicle).forward, 1.0F);

    racer().leave(racerObject.self);
    EXPECT_EQ(world->getStats().bodies, bodies);
    ASSERT_EQ(racer().race(racerObject.self, tree->getKey(), 0.0F, &driven, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(driven, 2U);
}

// The car that the C++ code hands over as an object is the one of the list, and a plugin takes it out of the world, while the car of a node goes only with its component.
TEST_F(ContractVehicles3DTest, APluginTakesOutTheCarOfTheAppButNotTheCarOfANode) {
    const std::shared_ptr<WheeledVehicle3D> car = makeCar({10.0F, 1.0F, 0.0F});
    const nodes3d::Node3D node = addCar({-10.0F, 1.0F, 0.0F});
    run(2);

    const auto vehicles = app.engine().getClient<Vehicles3DClient>();
    const Vehicles3DClient::VehicleOfWorld handed = vehicles.fromInstance({.type = app.engine().getTypes().get<WheeledVehicle3D>().getId(), .pointer = car.get()});
    EXPECT_EQ(handed.vehicle, car->getBody().getId());
    EXPECT_EQ(vehicles.getInstance(handed.world, handed.vehicle).pointer, car.get());
    vehicles.remove(handed.world, handed.vehicle);
    EXPECT_FALSE(car->isValid());
    EXPECT_EQ(getFailure([&] { static_cast<void>(vehicles.getGear(handed.world, handed.vehicle)); }), HAYLEN_RESULT_STALE);

    const Vehicles3DClient::VehicleOfWorld ofNode = vehicles.findOfNode(tree->getKey(), node.getKey());
    EXPECT_EQ(getFailure([&] { vehicles.remove(ofNode.world, ofNode.vehicle); }), HAYLEN_RESULT_INVALID);
    node.findComponent(physics().getVehicleType()).remove();
    EXPECT_EQ(getFailure([&] { static_cast<void>(vehicles.getGear(ofNode.world, ofNode.vehicle)); }), HAYLEN_RESULT_STALE);
}

} // namespace haylen::physics3d
