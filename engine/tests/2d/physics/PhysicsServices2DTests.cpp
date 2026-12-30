#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Backend2DProvider.hpp"
#include "haylen/2d/physics/Backends2DClient.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Character2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/StatePiece2D.hpp"
#include "haylen/2d/physics/StepHook2DProvider.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/WorldHelper2DProvider.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::physics2d {

// A plugin reaches 2D physics through the services of the contract alone: it finds the built-in backend, adds a backend of its own that the app picks in `haylen.json`, and steps the worlds of the app through hooks and helpers. A world on the backend of the plugin steps every scene to the same bits as a world on the built-in backend.
class PhysicsServices2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr int kSteps = 240;
    static constexpr int kSavedStep = 120;
    static constexpr const char* kRelayApp = R"({"name": "Test App", "identifier": "com.haylen.app.tests", "physics2d": {"backend": "relay"}})";

    // A backend of a plugin that hands each world the simulation of the built-in backend through the table of the contract, so every call of a world crosses the contract to the plugin and back to the engine.
    class RelayBackend final : public Backend2DProvider {
      public:
        explicit RelayBackend(Backend2DClient inner) noexcept : box2d(inner) {}

        [[nodiscard]] std::string_view getName() noexcept override {
            return "relay";
        }

        [[nodiscard]] PhysicsCapabilities2D getCapabilities() noexcept override {
            return box2d.getCapabilities();
        }

        [[nodiscard]] Simulation2DClient createSimulation(const Simulation2DClient::Settings& options) override {
            ++simulations;
            newest = box2d.createSimulation(options);
            return newest;
        }

        int simulations = 0;
        Simulation2DClient newest;

      private:
        Backend2DClient box2d;
    };

    // The plugin of the backend, which adds it through the registry of the contract under an owner that ends when the plugin stops or when the test ends it.
    class RelayPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.relay");
            definition.setName("Relay");
            definition.require(Backends2DClient::kName, backendsObject);
            definition.require(core::LifetimesClient::kName, lifetimesObject);
        }

        void start(core::Engine&) override {
            const Backends2DClient backends(backendsObject);
            owner = core::LifetimesClient(lifetimesObject).create({.parent = 0, .next = nullptr});
            backend = std::make_unique<RelayBackend>(backends.find("box2d"));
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
    class CountingHook final : public StepHook2DProvider {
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

    // A helper of a plugin whose state is one counter, which joins the saved states and the state hash of its world.
    class CounterHelper final : public WorldHelper2DProvider {
      public:
        void saveState(HaylenSink bytes) noexcept override {
            const HaylenPhysics2DStatePiece2D piece = StatePiece2D::toC({.data = std::as_bytes(std::span(&counter, 1)), .next = nullptr});
            bytes.write(bytes.user, &piece);
        }

        [[nodiscard]] std::uint64_t restoreState(std::span<const std::byte> state) override {
            if (state.size() < sizeof(counter)) {
                throw core::ContractError(HAYLEN_RESULT_INVALID, "The state of the counter ends early.");
            }

            std::memcpy(&counter, state.data(), sizeof(counter));
            return sizeof(counter);
        }

        [[nodiscard]] std::uint64_t hashLayout(std::uint64_t hash) noexcept override {
            return hash;
        }

        [[nodiscard]] std::uint64_t hashState(std::uint64_t hash) noexcept override {
            core::Fnv1a<std::uint64_t> mixed(hash);
            mixed.mix(counter);
            return mixed.getValue();
        }

        std::uint64_t counter = 0;
    };

    // A reader of the bodies of one place that looks for those of another place as each one arrives.
    struct NestedSearch {
        Simulation2DClient simulation;
        std::vector<HaylenHandle> found;

        static void collect(void* user, const void* item) {
            auto& search = *static_cast<NestedSearch*>(user);
            search.found.push_back(static_cast<const HaylenPhysics2DSimulation2DBodyEntry*>(item)->body);
            search.simulation.queryRect({1000.0F, -50.0F, 400.0F, 100.0F}, {.mask = ~0U}, HaylenSink{.write = &NestedSearch::skip, .user = nullptr});
        }

        static void skip(void*, const void*) {}
    };

    // A listener that makes every contact a little slippery, so the scenes cross the contact filter of the contract in every step.
    class SlipperyListener final : public ContactListener2D {
      public:
        void adjust(const ContactEvent2D&, Settings& settings) override {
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
        math::Vec2 walked{};
    };

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
        return CollisionShape2D::make(CollisionShape2D::Box{size});
    }

    // Stacks of crates, balls that fall through a sensor, a chain whose heavy end breaks off, a car, crates in water, a body that drops through a platform and a character that walks, then a save in the middle that the world restores and steps again.
    [[nodiscard]] static Outcome play(PhysicsWorld2D& world) {
        SlipperyListener listener;
        world.addContactListener(listener);
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({3000.0F, 40.0F}), .material = {.friction = 1.0F}, .position = {400.0F, 420.0F}}));
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({300.0F, 60.0F}), .sensor = true, .position = {660.0F, 0.0F}}));

        const std::shared_ptr<const CollisionShape2D> crate = box({32.0F, 32.0F});
        for (int level = 0; level < 6; ++level) {
            static_cast<void>(world.addBody({.shape = crate, .material = {.friction = 0.6F}, .position = {600.0F, 384.0F - 32.0F * static_cast<float>(level)}, .rotation = 0.05F * static_cast<float>(level)}));
        }

        const std::shared_ptr<const CollisionShape2D> ball = CollisionShape2D::make(CollisionShape2D::Circle{12.0F});
        for (int index = 0; index < 8; ++index) {
            static_cast<void>(world.addBody({.shape = ball, .material = {.restitution = 0.3F}, .position = {590.0F + 22.0F * static_cast<float>(index), -100.0F}}));
        }

        std::optional<Body2D> previous;
        for (int index = 0; index < 6; ++index) {
            const float x = 1200.0F + 24.0F * static_cast<float>(index);
            const Body2D link = world.addBody({.shape = box({24.0F, 8.0F}), .position = {x, 0.0F}});
            static_cast<void>(world.addJoint(Joint2D::Type::Hinge, link, previous, {.point = {x - 12.0F, 0.0F}}));
            previous = link;
        }

        const Body2D weight = world.addBody({.shape = ball, .material = {.density = 50.0F}, .position = {1350.0F, 0.0F}});
        static_cast<void>(world.addJoint(Joint2D::Type::Hinge, weight, previous, {.point = {1338.0F, 0.0F}, .breakForce = 1.0F}));

        Vehicle2D car(world, {.position = {200.0F, 340.0F}, .drive = Vehicle2D::Drive::All});
        ForceField2D water(world, {.kind = ForceField2D::Kind::Buoyancy, .position = {-1550.0F, 300.0F}, .size = {600.0F, 400.0F}, .density = 1.0F, .linearDrag = 2.0F, .angularDrag = 2.0F});
        static_cast<void>(world.addBody({.shape = box({40.0F, 30.0F}), .material = {.density = 0.6F}, .position = {-1600.0F, 100.0F}, .rotation = 0.2F}));
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = box({200.0F, 8.0F}), .material = {.oneWay = math::Vec2{0.0F, -1.0F}}, .position = {-800.0F, 300.0F}}));
        Body2D hero = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Capsule{{0.0F, -10.0F}, {0.0F, 10.0F}, 8.0F}), .position = {-800.0F, 260.0F}, .locks = {.rotation = true}});
        Character2D walker(world, {.shape = CollisionShape2D::make(CollisionShape2D::Capsule{.first = {0.0F, -12.0F}, .second = {0.0F, 12.0F}, .radius = 12.0F}), .position = {-300.0F, 360.0F}});

        Outcome outcome;
        PhysicsWorld2D::State saved;
        std::uint64_t hashAtSave = 0;
        for (int step = 0; step < kSteps; ++step) {
            car.setForward(step < 30 ? 0.0F : 1.0F);
            if (step == 90) {
                hero.dropThrough(0.2F);
            }
            if (step == kSavedStep) {
                world.save(saved);
                hashAtSave = world.computeStateHash();
            }

            outcome.walked += walker.move({2.0F, 4.0F});
            world.step(kStep);
            outcome.contactBegins += world.getContactBegins().size();
            outcome.sensorBegins += world.getSensorBegins().size();
            outcome.jointBreaks += world.getJointBreaks().size();
        }

        outcome.hash = world.computeStateHash();
        const std::optional<RaycastHit2D> hit = world.raycast(math::Ray2D{{620.0F, -400.0F}, {0.0F, 1.0F}, 1000.0F});
        outcome.rayDistance = hit ? hit->hit.distance : -1.0F;
        std::vector<Body2D> found;
        world.overlapShape(*box({400.0F, 200.0F}), {.position = {640.0F, 320.0F}}, found);
        outcome.overlaps = found.size();

        world.restore(saved);
        EXPECT_EQ(world.computeStateHash(), hashAtSave);
        for (int step = kSavedStep; step < kSteps; ++step) {
            car.setForward(1.0F);
            walker.move({2.0F, 4.0F});
            world.step(kStep);
        }

        outcome.restoredHash = world.computeStateHash();
        world.removeContactListener(listener);
        return outcome;
    }

    [[nodiscard]] Physics2DPlugin& physics() {
        return fixture.engine().getService<Physics2DPlugin>();
    }

    [[nodiscard]] std::shared_ptr<PhysicsWorld2D> createWorld() {
        const std::shared_ptr<nodes::World> made = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
        nodesWorlds.push_back(made);
        return physics().createWorld(*made, physics().getDefaultSettings());
    }

    [[nodiscard]] std::shared_ptr<PhysicsWorld2D> createWorld(std::string_view backend) {
        const std::shared_ptr<nodes::World> made = fixture.engine().getService<nodes::NodesPlugin>().createWorld();
        nodesWorlds.push_back(made);
        return physics().createWorld(*made, physics().getDefaultSettings(), physics().getBackends().get(backend));
    }

    static void collectWorld(void* user, const void* item) {
        const Worlds2DClient::World world = Worlds2DClient::World::fromC(*static_cast<const HaylenPhysics2DWorlds2DWorld*>(item));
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

TEST_F(PhysicsServices2DTest, TheBackendOfAPluginThatTheAppPicksStepsEverySceneToTheBitsOfTheBuiltInBackend) {
    ASSERT_NE(relay, nullptr);
    EXPECT_EQ(physics().getBackends().getSelected()->getName(), "relay");
    EXPECT_EQ(physics().getBackends().getNames(), (std::vector<std::string>{"box2d", "relay"}));

    const std::shared_ptr<PhysicsWorld2D> relayed = createWorld();
    const std::shared_ptr<PhysicsWorld2D> direct = createWorld("box2d");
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
    EXPECT_EQ(throughPlugin.walked.x, builtIn.walked.x);
    EXPECT_EQ(throughPlugin.walked.y, builtIn.walked.y);
    EXPECT_GT(builtIn.contactBegins, 0U);
    EXPECT_GT(builtIn.sensorBegins, 0U);
    EXPECT_EQ(builtIn.jointBreaks, 1U);
}

TEST_F(PhysicsServices2DTest, ABackendRefusesAChainedStructThatItDoesNotKnowOnlyWhenItIsRequired) {
    const HaylenStruct optional{.type = 0x7465737400000001ULL, .flags = 0, .next = nullptr};
    const HaylenStruct required{.type = 0x7465737400000002ULL, .flags = HAYLEN_STRUCT_REQUIRED, .next = &optional};
    for (const std::shared_ptr<PhysicsWorld2D>& world : {createWorld(), createWorld("box2d")}) {
        const Body2D body = world->addBody({.shape = box({10.0F, 10.0F}), .next = &optional});
        EXPECT_TRUE(body.isValid());
        try {
            static_cast<void>(world->addBody({.shape = box({10.0F, 10.0F}), .next = &required}));
            FAIL() << "A body took a required struct that its backend does not know.";
        } catch (const core::ContractError& refusal) {
            EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_UNSUPPORTED);
        }

        EXPECT_EQ(world->getBodyCount(), 1U);
    }
}

TEST_F(PhysicsServices2DTest, ASinkThatAsksTheSimulationAgainStillReceivesEveryItemOfItsOwnQuery) {
    const std::shared_ptr<PhysicsWorld2D> world = createWorld();
    std::vector<HaylenHandle> near;
    for (int index = 0; index < 3; ++index) {
        near.push_back(world->addBody({.shape = box({10.0F, 10.0F}), .position = {100.0F * static_cast<float>(index), 0.0F}}).getId());
        static_cast<void>(world->addBody({.shape = box({10.0F, 10.0F}), .position = {1100.0F + 100.0F * static_cast<float>(index), 0.0F}}));
    }

    NestedSearch search{.simulation = relay->backend->newest, .found = {}};
    search.simulation.queryRect({-50.0F, -50.0F, 400.0F, 100.0F}, {.mask = ~0U}, HaylenSink{.write = &NestedSearch::collect, .user = &search});
    std::ranges::sort(near);
    std::ranges::sort(search.found);
    EXPECT_EQ(search.found, near);
}

TEST_F(PhysicsServices2DTest, AddsTheStepHooksAndHelpersOfAPluginToAWorldUntilTheirOwnerEnds) {
    const Worlds2DClient worlds = fixture.engine().getClient<Worlds2DClient>();
    std::vector<std::string> earlier;
    worlds.listWorlds(HaylenSink{.write = &PhysicsServices2DTest::collectWorld, .user = &earlier});
    const std::shared_ptr<PhysicsWorld2D> world = createWorld("box2d");
    std::vector<std::string> listed;
    worlds.listWorlds(HaylenSink{.write = &PhysicsServices2DTest::collectWorld, .user = &listed});
    ASSERT_EQ(listed.size(), earlier.size() + 1);
    const auto added = std::ranges::find_if(listed, [&earlier](const std::string& entry) { return std::ranges::find(earlier, entry) == earlier.end(); });
    ASSERT_NE(added, listed.end());
    const HaylenHandle handle = std::stoull(*added);
    EXPECT_EQ(*added, std::to_string(handle) + " box2d");

    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    CountingHook hook;
    CounterHelper helper;
    worlds.addStepHook(handle, Worlds2DClient::StepPhase::Before, hook.getClient(), owner);
    worlds.addHelper(handle, helper.getClient(), owner);
    world->step(kStep);
    EXPECT_EQ(hook.runs, 1);
    EXPECT_EQ(hook.ranIn, handle);
    EXPECT_EQ(hook.seconds, kStep);

    // The counter joins the state hash, and a restore takes it back.
    PhysicsWorld2D::State saved;
    world->save(saved);
    const std::uint64_t before = world->computeStateHash();
    helper.counter = 7;
    EXPECT_NE(world->computeStateHash(), before);
    world->restore(saved);
    EXPECT_EQ(helper.counter, 0U);
    EXPECT_EQ(world->computeStateHash(), before);

    lifetimes.end(owner);
    world->step(kStep);
    EXPECT_EQ(hook.runs, 1);
    const std::uint64_t alone = world->computeStateHash();
    helper.counter = 9;
    EXPECT_EQ(world->computeStateHash(), alone);

    world->destroy();
    try {
        worlds.addStepHook(handle, Worlds2DClient::StepPhase::After, hook.getClient(), lifetimes.create({.parent = 0, .next = nullptr}));
        FAIL() << "A hook joined a world that ended.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_STALE);
    }
}

TEST_F(PhysicsServices2DTest, ABackendThatLeavesDestroysItsWorldsAndKeepsNewWorldsFromAnotherBackend) {
    const std::shared_ptr<PhysicsWorld2D> relayed = createWorld();
    const std::shared_ptr<PhysicsWorld2D> direct = createWorld("box2d");
    relay->leave();
    EXPECT_TRUE(relayed->isDestroyed());
    EXPECT_FALSE(direct->isDestroyed());
    EXPECT_FALSE(physics().getBackends().contains("relay"));

    try {
        static_cast<void>(createWorld());
        FAIL() << "A world took another backend than the one that the app picks.";
    } catch (const std::invalid_argument& refusal) {
        EXPECT_STREQ(refusal.what(), "The 2D physics backend \"relay\" that new worlds take is not registered. The registered backends are \"box2d\".");
    }
}

TEST_F(PhysicsServices2DTest, FindsOnlyTheBackendsThatAreRegistered) {
    const Backends2DClient backends = fixture.engine().getClient<Backends2DClient>();
    EXPECT_EQ(backends.find("box2d").getName(), "box2d");
    EXPECT_EQ(backends.find("relay").getName(), "relay");
    try {
        static_cast<void>(backends.find("acme"));
        FAIL() << "An unknown backend was found.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_NOT_FOUND);
    }

    RelayBackend twin(backends.find("box2d"));
    const core::LifetimesClient lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    try {
        backends.add(twin.getClient(), lifetimes.create({.parent = 0, .next = nullptr}));
        FAIL() << "A second backend of one name was added.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
    }
}

} // namespace haylen::physics2d
