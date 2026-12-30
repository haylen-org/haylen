#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/Backend3DProvider.hpp"
#include "haylen/3d/physics/Backends3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Character3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RigidCharacter3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/3d/physics/StepHook3DProvider.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::physics3d {

// A plugin reaches 3D physics through the services of the contract alone: it finds the built-in backend, adds a backend of its own that the app picks in `haylen.json`, and steps the worlds of the app through hooks. A world on the backend of the plugin steps every scene to the same bits as a world on the built-in backend.
class PhysicsServices3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kSteps = 240;
    static constexpr int kSavedStep = 120;
    static constexpr const char* kRelayApp = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "physics3d": {"backend": "relay"}})";

    // A backend of a plugin that hands each world the simulation and the shapes of the built-in backend through the tables of the contract, so every call of a world crosses the contract to the plugin and back to the engine.
    class RelayBackend final : public Backend3DProvider {
      public:
        explicit RelayBackend(Backend3DClient inner) noexcept : Backend3DProvider(this), jolt(inner) {}

        [[nodiscard]] std::string_view getName() noexcept override {
            return "relay";
        }

        [[nodiscard]] PhysicsCapabilities3D getCapabilities() noexcept override {
            return jolt.getCapabilities();
        }

        [[nodiscard]] Simulation3DClient createSimulation(const Simulation3DClient::Settings& options) override {
            ++simulations;
            return jolt.createSimulation(options);
        }

        [[nodiscard]] Shape3DClient createShape(const Backend3DClient::ShapeSettings& options) override {
            return jolt.createShape(options);
        }

        [[nodiscard]] SoftBodyShape3DClient createSoftBodyShape(const Backend3DClient::SoftBodyShapeSettings& options) override {
            return jolt.createSoftBodyShape(options);
        }

        int simulations = 0;

      private:
        Backend3DClient jolt;
    };

    // The plugin of the backend, which adds it through the registry of the contract under an owner that ends when the plugin stops or when the test ends it.
    class RelayPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.relay");
            definition.setName("Relay");
            definition.require(Backends3DClient::kName, backendsObject);
            definition.require(core::LifetimesClient::kName, lifetimesObject);
        }

        void start(core::Engine&) override {
            const Backends3DClient backends(backendsObject);
            owner = core::LifetimesClient(lifetimesObject).create({.parent = 0, .next = nullptr});
            backend = std::make_unique<RelayBackend>(backends.find("jolt"));
            backends.add(backend->getClient(), owner);
        }

        void stop(core::Engine&) override {
            leave();
            backend.reset();
        }

        void leave() const noexcept {
            core::LifetimesClient(lifetimesObject).end(owner);
        }

        std::unique_ptr<RelayBackend> backend;

      private:
        HaylenObject backendsObject{};
        HaylenObject lifetimesObject{};
        HaylenOwner owner = 0;
    };

    // A hook of a plugin that counts the steps of the world it runs in.
    class CountingHook final : public StepHook3DProvider {
      public:
        void run(HaylenHandle world, float deltaSeconds) override {
            ++runs;
            ranIn = world;
            seconds = deltaSeconds;
        }

        int runs = 0;
        HaylenHandle ranIn = 0;
        float seconds = 0.0F;
    };

    // A listener that makes every contact a little slippery, so the scenes cross the contact filter of the contract in every step.
    class SlipperyListener final : public ContactListener3D {
      public:
        void adjust(const ContactEvent3D&, Settings& settings) override {
            settings.friction *= 0.5F;
        }
    };

    // What a scene did, which a world on every backend must reach bit for bit.
    struct Outcome {
        std::uint64_t hash = 0;
        std::uint64_t restoredHash = 0;
        std::size_t contactBegins = 0;
        std::size_t sensorBegins = 0;
        std::size_t jointBreaks = 0;
        float rayDistance = 0.0F;
        std::size_t overlaps = 0;
        math::Vec3 walked{};
        math::Vec3 clothCorner{};
    };

    [[nodiscard]] static std::shared_ptr<const CollisionShape3D> make(const PhysicsWorld3D& world, CollisionShape3D::Geometry geometry, float density = 1000.0F) {
        return world.getBackend().createShape({.geometry = std::move(geometry), .density = density});
    }

    // Stacks of crates, balls that fall through a sensor, a chain whose heavy end breaks off, a car, a crate in water, a cloth, a character and a rigid character that walk, then a save in the middle that the world restores and steps again.
    [[nodiscard]] static Outcome play(PhysicsWorld3D& world) {
        SlipperyListener listener;
        world.addContactListener(listener);
        world.addBody({.type = Body3D::Type::Static, .shape = make(world, CollisionShape3D::Box{.size = {60.0F, 1.0F, 60.0F}}), .position = {0.0F, -0.5F, 0.0F}, .friction = 1.0F});
        world.addBody({.type = Body3D::Type::Static, .shape = make(world, CollisionShape3D::Box{.size = {4.0F, 0.5F, 4.0F}}), .position = {0.0F, 6.0F, -12.0F}, .sensor = true});

        const std::shared_ptr<const CollisionShape3D> crate = make(world, CollisionShape3D::Box{.size = {0.8F, 0.8F, 0.8F}}, 300.0F);
        for (int level = 0; level < 6; ++level) {
            const math::Quat turn = math::Quat::fromAxisAngle({0.0F, 1.0F, 0.0F}, 0.1F * static_cast<float>(level));
            world.addBody({.shape = crate, .position = {0.0F, 0.4F + 0.8F * static_cast<float>(level), -8.0F}, .rotation = turn, .friction = 0.6F});
        }

        const std::shared_ptr<const CollisionShape3D> ball = make(world, CollisionShape3D::Sphere{.radius = 0.3F});
        for (int index = 0; index < 6; ++index) {
            world.addBody({.shape = ball, .position = {-1.0F + 0.4F * static_cast<float>(index), 9.0F, -12.0F}, .restitution = 0.3F});
        }

        const std::shared_ptr<const CollisionShape3D> link = make(world, CollisionShape3D::Capsule{.height = 0.4F, .radius = 0.1F});
        std::optional<Body3D> previous;
        for (int index = 0; index < 6; ++index) {
            const float x = 8.0F + 0.6F * static_cast<float>(index);
            const Body3D body = world.addBody({.shape = link, .position = {x, 6.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, 1.5707964F)});
            world.addJoint(Joint3D::Type::Point, body, previous, {.point = {x - 0.3F, 6.0F, 0.0F}});
            previous = body;
        }

        const Body3D weight = world.addBody({.shape = make(world, CollisionShape3D::Sphere{.radius = 0.4F}, 20000.0F), .position = {11.9F, 6.0F, 0.0F}});
        world.addJoint(Joint3D::Type::Point, weight, previous, {.point = {11.6F, 6.0F, 0.0F}, .breakForce = 10.0F});

        WheeledVehicle3D::Options car{.shape = make(world, CollisionShape3D::Box{.size = {1.8F, 0.6F, 4.0F}}), .position = {0.0F, 1.0F, 6.0F}, .centerOfMass = math::Vec3{0.0F, -0.3F, 0.0F}};
        for (const math::Vec3 position : {math::Vec3{-0.9F, -0.3F, -1.4F}, math::Vec3{0.9F, -0.3F, -1.4F}, math::Vec3{-0.9F, -0.3F, 1.4F}, math::Vec3{0.9F, -0.3F, 1.4F}}) {
            car.wheels.push_back({.position = position, .maxSteerAngle = position.z < 0.0F ? 0.5F : 0.0F});
        }

        car.differentials.push_back({.leftWheel = 0, .rightWheel = 1});
        WheeledVehicle3D vehicle(world, car);
        ForceField3D water(world, {.kind = ForceField3D::Kind::Buoyancy, .position = {-20.0F, -5.0F, 0.0F}, .size = {10.0F, 10.0F, 10.0F}, .linearDrag = 0.5F, .angularDrag = 0.05F});
        world.addBody({.shape = make(world, CollisionShape3D::Box{.size = {1.0F, 0.6F, 1.4F}}, 400.0F), .position = {-20.0F, 2.0F, 0.0F}, .rotation = math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, 0.2F)});

        const std::shared_ptr<const SoftBodyShape3D> sheet = world.getBackend().createSoftBodyShape(SoftBodyShape3D::Settings::cloth({.width = 2.0F, .height = 2.0F, .columns = 5, .rows = 5, .pin = SoftBodyShape3D::Cloth::Pin::TopCorners}));
        SoftBody3D cloth = world.addSoftBody({.shape = sheet, .position = {6.0F, 3.0F, -6.0F}});

        Character3D walker(world, {.shape = make(world, CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F}), .position = {-6.0F, 0.9F, -4.0F}});
        RigidCharacter3D runner(world, {.shape = make(world, CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F}), .position = {-6.0F, 0.9F, 4.0F}});

        Outcome outcome;
        PhysicsWorld3D::State saved;
        std::uint64_t hashAtSave = 0;
        for (int step = 0; step < kSteps; ++step) {
            vehicle.setInput({.forward = step < 30 ? 0.0F : 1.0F, .right = step < kSteps / 2 ? 0.0F : 0.4F});
            walker.setVelocity({1.5F, walker.getVelocity().y, 0.0F});
            runner.setVelocity({1.5F, 0.0F, 0.0F});
            if (step == kSavedStep) {
                world.save(saved);
                hashAtSave = world.computeStateHash();
            }

            world.step(kStep);
            outcome.contactBegins += world.getContactBegins().size();
            outcome.sensorBegins += world.getSensorBegins().size();
            outcome.jointBreaks += world.getJointBreaks().size();
        }

        outcome.hash = world.computeStateHash();
        outcome.walked = walker.getTransform().position;
        std::vector<float> vertices(cloth.getVertexCount() * 3);
        cloth.readVertices(SoftBody3D::VertexData::Position, vertices);
        outcome.clothCorner = {vertices[vertices.size() - 3], vertices[vertices.size() - 2], vertices[vertices.size() - 1]};
        const std::optional<RaycastHit3D> hit = world.raycast(math::Ray3D{{0.0F, 20.0F, -8.0F}, {0.0F, -1.0F, 0.0F}, 40.0F});
        outcome.rayDistance = hit ? hit->hit.distance : -1.0F;
        std::vector<Body3D> found;
        world.overlapShape(*crate, {.position = {0.0F, 2.0F, -8.0F}}, found);
        outcome.overlaps = found.size();

        world.restore(saved);
        EXPECT_EQ(world.computeStateHash(), hashAtSave);
        for (int step = kSavedStep; step < kSteps; ++step) {
            vehicle.setInput({.forward = 1.0F, .right = step < kSteps / 2 ? 0.0F : 0.4F});
            world.step(kStep);
        }

        outcome.restoredHash = world.computeStateHash();
        world.removeContactListener(listener);
        return outcome;
    }

    [[nodiscard]] Physics3DPlugin& physics() {
        return fixture.engine().getService<Physics3DPlugin>();
    }

    [[nodiscard]] std::shared_ptr<PhysicsWorld3D> createWorld() {
        const std::shared_ptr<nodes::World> made = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
        nodesWorlds.push_back(made);
        return physics().createWorld(*made, physics().getDefaultSettings());
    }

    [[nodiscard]] std::shared_ptr<PhysicsWorld3D> createWorld(std::string_view backend) {
        const std::shared_ptr<nodes::World> made = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
        nodesWorlds.push_back(made);
        return physics().createWorld(*made, physics().getDefaultSettings(), physics().getBackends().get(backend));
    }

    static void collectWorld(void* user, const void* item) {
        const Worlds3DClient::World world = Worlds3DClient::World::fromC(*static_cast<const HaylenPhysics3DWorlds3DWorld*>(item));
        static_cast<std::vector<std::string>*>(user)->push_back(std::to_string(world.world) + " " + std::string(world.backend));
    }

    RelayPlugin* relay = nullptr;
    // clang-format off
    test::EngineFixture fixture{{{"haylen.json", kRelayApp}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        auto plugin = std::make_unique<RelayPlugin>();
        relay = plugin.get();
        set.add(std::move(plugin));
    })};
    // clang-format on
    std::vector<std::shared_ptr<nodes::World>> nodesWorlds;
};

TEST_F(PhysicsServices3DTest, TheBackendOfAPluginThatTheAppPicksStepsEverySceneToTheBitsOfTheBuiltInBackend) {
    ASSERT_NE(relay, nullptr);
    EXPECT_EQ(physics().getBackends().getSelected()->getName(), "relay");
    EXPECT_EQ(physics().getBackends().getNames(), (std::vector<std::string>{"jolt", "relay"}));

    const std::shared_ptr<PhysicsWorld3D> relayed = createWorld();
    const std::shared_ptr<PhysicsWorld3D> direct = createWorld("jolt");
    EXPECT_EQ(relayed->getBackendName(), "relay");
    EXPECT_EQ(relay->backend->simulations, 1);

    const Outcome throughPlugin = play(*relayed);
    const Outcome builtIn = play(*direct);
    EXPECT_EQ(throughPlugin.hash, builtIn.hash);
    EXPECT_EQ(throughPlugin.restoredHash, builtIn.restoredHash);
    EXPECT_EQ(throughPlugin.contactBegins, builtIn.contactBegins);
    EXPECT_EQ(throughPlugin.sensorBegins, builtIn.sensorBegins);
    EXPECT_EQ(throughPlugin.jointBreaks, builtIn.jointBreaks);
    EXPECT_EQ(throughPlugin.rayDistance, builtIn.rayDistance);
    EXPECT_EQ(throughPlugin.overlaps, builtIn.overlaps);
    EXPECT_EQ(throughPlugin.walked, builtIn.walked);
    EXPECT_EQ(throughPlugin.clothCorner, builtIn.clothCorner);
    EXPECT_GT(builtIn.contactBegins, 0U);
    EXPECT_GT(builtIn.sensorBegins, 0U);
    EXPECT_EQ(builtIn.jointBreaks, 1U);
}

TEST_F(PhysicsServices3DTest, ABackendRefusesAChainedStructThatItDoesNotKnowOnlyWhenItIsRequired) {
    const HaylenStruct optional{.type = 0x7465737400000001ULL, .flags = 0, .next = nullptr};
    const HaylenStruct required{.type = 0x7465737400000002ULL, .flags = HAYLEN_STRUCT_REQUIRED, .next = &optional};
    for (const std::shared_ptr<PhysicsWorld3D>& world : {createWorld(), createWorld("jolt")}) {
        const std::shared_ptr<const CollisionShape3D> box = make(*world, CollisionShape3D::Box{});
        const Body3D body = world->addBody({.shape = box, .next = &optional});
        EXPECT_TRUE(body.isValid());
        try {
            static_cast<void>(world->addBody({.shape = box, .next = &required}));
            FAIL() << "A body took a required struct that its backend does not know.";
        } catch (const core::ContractError& refusal) {
            EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        }

        EXPECT_EQ(world->getStats().bodies, 1);
    }
}

TEST_F(PhysicsServices3DTest, AddsTheStepHooksOfAPluginToAWorldUntilTheirOwnerEnds) {
    const Worlds3DClient worlds = fixture.engine().getClient<Worlds3DClient>();
    std::vector<std::string> earlier;
    worlds.listWorlds(HaylenSink{.write = &PhysicsServices3DTest::collectWorld, .user = &earlier});
    const std::shared_ptr<PhysicsWorld3D> world = createWorld("jolt");
    std::vector<std::string> listed;
    worlds.listWorlds(HaylenSink{.write = &PhysicsServices3DTest::collectWorld, .user = &listed});
    ASSERT_EQ(listed.size(), earlier.size() + 1);
    const auto added = std::ranges::find_if(listed, [&earlier](const std::string& entry) { return std::ranges::find(earlier, entry) == earlier.end(); });
    ASSERT_NE(added, listed.end());
    const HaylenHandle handle = std::stoull(*added);
    EXPECT_EQ(*added, std::to_string(handle) + " jolt");

    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    CountingHook hook;
    worlds.addStepHook(handle, Worlds3DClient::StepPhase::Before, hook.getClient(), owner);
    world->step(kStep);
    EXPECT_EQ(hook.runs, 1);
    EXPECT_EQ(hook.ranIn, handle);
    EXPECT_EQ(hook.seconds, kStep);

    lifetimes.end(owner);
    world->step(kStep);
    EXPECT_EQ(hook.runs, 1);

    world->destroy();
    try {
        worlds.addStepHook(handle, Worlds3DClient::StepPhase::After, hook.getClient(), lifetimes.create({.parent = 0, .next = nullptr}));
        FAIL() << "A hook joined a world that ended.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_STALE);
    }
}

TEST_F(PhysicsServices3DTest, ABackendThatLeavesDestroysItsWorldsAndKeepsNewWorldsFromAnotherBackend) {
    const std::shared_ptr<PhysicsWorld3D> relayed = createWorld();
    const std::shared_ptr<PhysicsWorld3D> direct = createWorld("jolt");
    relay->leave();
    EXPECT_TRUE(relayed->isDestroyed());
    EXPECT_FALSE(direct->isDestroyed());
    EXPECT_FALSE(physics().getBackends().contains("relay"));

    try {
        static_cast<void>(createWorld());
        FAIL() << "A world took another backend than the one that the app picks.";
    } catch (const std::invalid_argument& refusal) {
        EXPECT_STREQ(refusal.what(), "The 3D physics backend \"relay\" that new worlds take is not registered. The registered backends are \"jolt\".");
    }
}

TEST_F(PhysicsServices3DTest, FindsOnlyTheBackendsThatAreRegistered) {
    const Backends3DClient backends = fixture.engine().getClient<Backends3DClient>();
    EXPECT_EQ(backends.find("jolt").getName(), "jolt");
    EXPECT_EQ(backends.find("relay").getName(), "relay");
    try {
        static_cast<void>(backends.find("acme"));
        FAIL() << "An unknown backend was found.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_NOT_FOUND);
    }

    RelayBackend twin(backends.find("jolt"));
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    try {
        backends.add(twin.getClient(), lifetimes.create({.parent = 0, .next = nullptr}));
        FAIL() << "A second backend of one name was added.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::physics3d
