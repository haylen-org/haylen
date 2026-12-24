#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <vector>

#include "KartPlugin.h"
#include "haylen/2d/nodes/NodeTree2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/Vehicles2DClient.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

// Plugins of every language add and drive the vehicles of the app through `haylen.physics2d.Vehicles2D`.
class ContractVehicles2DTest : public ::testing::Test {
  protected:
    static constexpr double kStep = 1.0 / 60.0;

    void SetUp() override {
        nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
        world = app.engine().getService<Physics2DPlugin>().getWorld(*nodesWorld);
        tree = nodesWorld->getTree<nodes2d::NodeTree2D>()->getKey();
        kartObject = app.engine().findObject(core::Names::intern(TEST_KART_SERVICE));
    }

    [[nodiscard]] const TestKartTable& kart() const {
        return *static_cast<const TestKartTable*>(kartObject.table);
    }

    // The vehicles of the world as a plugin lists them, each named by its body.
    [[nodiscard]] std::vector<HaylenHandle> listVehicles() {
        std::vector<HaylenHandle> found;
        // clang-format off
        const HaylenSink sink{.write = [](void* list, const void* item) { static_cast<std::vector<HaylenHandle>*>(list)->push_back(static_cast<const HaylenPhysics2DVehicles2DVehicleEntry*>(item)->vehicle); }, .user = &found};
        // clang-format on
        app.engine().getClient<Vehicles2DClient>().listVehicles(app.engine().getClient<Worlds2DClient>().getOfTree(tree), sink);
        return found;
    }

    void run(int steps) {
        for (int step = 0; step < steps; ++step) {
            world->step(static_cast<float>(kStep));
            app.frames(1, kStep);
        }
    }

    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-kart", .entry = &haylen_plugin_c_kart}}}};
    std::shared_ptr<nodes::World> nodesWorld;
    std::shared_ptr<PhysicsWorld2D> world;
    std::uint64_t tree = 0;
    HaylenObject kartObject{};
};

// The plugin gives the throttle and the steering to its own car and to one of the C++ code of the app on a track seen from above, which both drive off to the right, and only its own car leaves with it.
TEST_F(ContractVehicles2DTest, APluginDrivesItsCarAndTheOneOfTheApp) {
    world->setGravity({});
    const auto car = std::make_shared<TopDownVehicle2D>(*world, TopDownVehicle2D::Options{});
    ASSERT_EQ(kart().enter(kartObject.self, tree, {0.0F, 600.0F}, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(world->getBodyCount(), 2U);

    std::uint32_t driven = 0;
    ASSERT_EQ(kart().race(kartObject.self, tree, 1.0F, 0.2F, &driven, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(driven, 2U);
    run(60);
    for (const HaylenHandle vehicle : listVehicles()) {
        const Body2D body(world.get(), vehicle);
        EXPECT_GT(body.getPosition().x, 100.0F);
        EXPECT_GT(body.getRotation(), 0.1F);
    }

    kart().leave(kartObject.self);
    EXPECT_TRUE(car->isValid());
    EXPECT_EQ(world->getBodyCount(), 1U);
    ASSERT_EQ(kart().race(kartObject.self, tree, 0.0F, 0.0F, &driven, nullptr), HAYLEN_RESULT_OK);
    EXPECT_EQ(driven, 1U);
}

// The car seen from the side that the C++ code hands over as an object is the one that a plugin drives over the ground, reaches by its wheels and takes out of the world.
TEST_F(ContractVehicles2DTest, APluginTakesOverTheCarThatTheAppHandsIt) {
    static_cast<void>(world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{.size = {8000.0F, 40.0F}}), .position = {0.0F, 320.0F}}));
    const auto car = std::make_shared<Vehicle2D>(*world, Vehicle2D::Options{.position = {0.0F, 240.0F}});
    run(60);

    const auto vehicles = app.engine().getClient<Vehicles2DClient>();
    const Vehicles2DClient::VehicleOfWorld handed = vehicles.fromInstance({.type = app.engine().getTypes().get<Vehicle2D>().getId(), .pointer = car.get()});
    EXPECT_EQ(handed.vehicle, car->getBody().getId());
    EXPECT_EQ(vehicles.getInstance(handed.world, handed.vehicle).pointer, car.get());
    EXPECT_EQ(vehicles.getWheels(handed.world, handed.vehicle).frontWheel, car->getFrontWheel().getId());

    vehicles.setInput(handed.world, handed.vehicle, {.forward = 1.0F});
    run(60);
    const Vehicles2DClient::State state = vehicles.getState(handed.world, handed.vehicle);
    EXPECT_TRUE(state.onGround);
    EXPECT_GT(state.speed, 100.0F);

    vehicles.remove(handed.world, handed.vehicle);
    EXPECT_FALSE(car->isValid());
    EXPECT_EQ(world->getBodyCount(), 1U);
    try {
        static_cast<void>(vehicles.getState(handed.world, handed.vehicle));
        ADD_FAILURE() << "The removed vehicle still answers.";
    } catch (const core::ContractError& failure) {
        EXPECT_EQ(failure.getResult(), HAYLEN_RESULT_STALE);
    }
}

} // namespace haylen::physics2d
