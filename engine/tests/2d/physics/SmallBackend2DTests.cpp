#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Backend2DProvider.hpp"
#include "haylen/2d/physics/Backends2DClient.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ForceField2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/math/Ray2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::physics2d {

// A backend of a plugin that writes only what every backend has, so everything else depends on the capabilities that it names.
class SmallBackend2DTest : public ::testing::Test {
  protected:
    // Holds one body, which never moves by itself.
    class SmallSimulation final : public Simulation2DProvider {
      public:
        explicit SmallSimulation(const Simulation2DClient::Settings& options) : Simulation2DProvider(this), settings(options) {}

        void step(float) noexcept override {}
        void readEvents(Simulation2DClient::Event, HaylenSink) noexcept override {}
        void readMoves(HaylenSink) noexcept override {}
        void configure(const Simulation2DClient::Settings& options) override {
            settings = options;
        }
        [[nodiscard]] Simulation2DClient::Settings getSettings() noexcept override {
            return settings;
        }
        [[nodiscard]] Simulation2DClient::Stats getStats() noexcept override {
            return {.bodies = alive ? 1 : 0, .activeBodies = awake ? 1 : 0};
        }
        [[nodiscard]] HaylenHandle addBody(const Simulation2DClient::BodyOptions& options) override {
            place = {.position = options.position, .rotation = options.rotation};
            velocity = options.linearVelocity;
            spin = options.angularVelocity;
            alive = true;
            return kBody;
        }
        void destroyBody(HaylenHandle) noexcept override {
            alive = false;
        }
        [[nodiscard]] bool isBodyValid(HaylenHandle body) noexcept override {
            return alive && body == kBody;
        }
        [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle) noexcept override {
            return 0;
        }
        [[nodiscard]] Simulation2DClient::BodyType getBodyType(HaylenHandle) noexcept override {
            return Simulation2DClient::BodyType::Dynamic;
        }
        void setBodyType(HaylenHandle, Simulation2DClient::BodyType) noexcept override {}
        [[nodiscard]] Simulation2DClient::BodyTransform getBodyTransform(HaylenHandle) noexcept override {
            return place;
        }
        void setBodyTransform(HaylenHandle, const Simulation2DClient::BodyTransform& value) override {
            place = value;
        }
        void moveBody(HaylenHandle, const Simulation2DClient::BodyTransform&, float) override {}
        [[nodiscard]] math::Vec2 getBodyVector(HaylenHandle, Simulation2DClient::BodyVector which) noexcept override {
            return which == Simulation2DClient::BodyVector::LinearVelocity ? velocity : place.position;
        }
        void setBodyLinearVelocity(HaylenHandle, math::Vec2 value) noexcept override {
            velocity = value;
        }
        [[nodiscard]] float getBodyValue(HaylenHandle, Simulation2DClient::BodyValue which) noexcept override {
            return which == Simulation2DClient::BodyValue::AngularVelocity ? spin : 0.0F;
        }
        void setBodyValue(HaylenHandle, Simulation2DClient::BodyValue, float) noexcept override {}
        [[nodiscard]] bool hasBodyFlag(HaylenHandle, Simulation2DClient::BodyFlag) noexcept override {
            return awake;
        }
        void enableBodyFlag(HaylenHandle, Simulation2DClient::BodyFlag which) noexcept override {
            awake = awake || which == Simulation2DClient::BodyFlag::Awake;
        }
        void disableBodyFlag(HaylenHandle, Simulation2DClient::BodyFlag which) noexcept override {
            awake = awake && which != Simulation2DClient::BodyFlag::Awake;
        }
        [[nodiscard]] Simulation2DClient::MassData getMassData(HaylenHandle) noexcept override {
            return {.mass = 1.0F};
        }
        void pushBody(HaylenHandle, const Simulation2DClient::Push&) override {}
        void turnBody(HaylenHandle, const Simulation2DClient::Turn&) override {}
        void setBodyShape(HaylenHandle, const Simulation2DClient::BodyShape&) override {}
        [[nodiscard]] math::Rect2D getBodyBounds(HaylenHandle) noexcept override {
            return {};
        }
        [[nodiscard]] std::uint32_t getBodyCategory(HaylenHandle) noexcept override {
            return 1;
        }
        void release() noexcept override {
            delete this;
        }

      private:
        static constexpr HaylenHandle kBody = 1;

        Simulation2DClient::Settings settings;
        Simulation2DClient::BodyTransform place;
        math::Vec2 velocity;
        float spin = 0.0F;
        bool alive = false;
        bool awake = true;
    };

    class SmallBackend final : public Backend2DProvider {
      public:
        [[nodiscard]] std::string_view getName() noexcept override {
            return "small";
        }
        [[nodiscard]] PhysicsCapabilities2D getCapabilities() noexcept override {
            return {.joints = joints};
        }
        [[nodiscard]] Simulation2DClient createSimulation(const Simulation2DClient::Settings& options) override {
            return whole.isPresent() ? whole.createSimulation(options) : (new SmallSimulation(options))->getClient();
        }

        bool joints = false;
        Backend2DClient whole;
    };

    class SmallPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.small");
            definition.setName("Small");
            definition.require(Backends2DClient::kName, backendsObject);
        }

        // The registry reads the capabilities as it takes the backend, so each change adds the backend again.
        void add(bool joints, bool whole) {
            const Backends2DClient backends(backendsObject);
            if (added != 0) {
                backends.remove(added);
            }

            backend.joints = joints;
            backend.whole = whole ? backends.find("box2d") : Backend2DClient();
            added = backends.add(backend.getClient(), getOwner());
        }

        void stop(core::Engine&) override {
            Backends2DClient(backendsObject).remove(added);
        }

      private:
        HaylenObject backendsObject{};
        HaylenHandle added = 0;
        SmallBackend backend;
    };

    [[nodiscard]] PhysicsWorld2D createWorld() {
        return PhysicsWorld2D({}, fixture.engine().getService<Physics2DPlugin>().getBackends().get("small"));
    }

    // The sentence of a call that fails with the result, or an empty text for one that does not.
    [[nodiscard]] static std::string failureOf(HaylenResult result, const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult() == result ? error.what() : "";
        }

        return {};
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> circle() {
        return CollisionShape2D::make(CollisionShape2D::Circle{.radius = 8.0F});
    }

    SmallPlugin* small = nullptr;
    // clang-format off
    test::EngineFixture fixture{{}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        auto plugin = std::make_unique<SmallPlugin>();
        small = plugin.get();
        set.add(std::move(plugin));
    })};
    // clang-format on
};

TEST_F(SmallBackend2DTest, RefusesAWorldWhoseSimulationDoesNotMatchTheCapabilities) {
    small->add(true, false);
    EXPECT_EQ(failureOf(HAYLEN_RESULT_FAILED, [this] { static_cast<void>(createWorld()); }), "The 2D physics backend \"small\" names the capability \"joints\", and its simulation lacks the function \"readJointBreaks\". Write the function, or leave the capability unnamed.");

    small->add(false, true);
    EXPECT_EQ(failureOf(HAYLEN_RESULT_FAILED, [this] { static_cast<void>(createWorld()); }), "The 2D physics backend \"small\" gives the function \"readJointBreaks\" in its simulation without naming the capability \"joints\". Name the capability, or leave the function out.");
}

// An option that needs a capability asks for it as a call does, and a helper of a world fails as it is made, not in the next step.
TEST_F(SmallBackend2DTest, AnswersUnsupportedForWhatItsCapabilitiesLeaveOut) {
    small->add(false, false);
    PhysicsWorld2D world = createWorld();
    EXPECT_FALSE(world.getCapabilities().joints);
    const Body2D body = world.addBody({.shape = circle()});

    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(world.addJoint(Joint2D::Type::Hinge, body, std::nullopt, {})); }), "The 2D physics backend \"small\" simulates no joints.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(world.raycast(math::Ray2D{{}, {1.0F, 0.0F}, 10.0F})); }), "The 2D physics backend \"small\" casts no rays.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(world.addBody({.shape = circle(), .locks = {.rotation = true}})); }), "The 2D physics backend \"small\" locks no motion of a body.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { const ForceField2D field(world, {.radius = 50.0F}); }), "The 2D physics backend \"small\" tells no parts of its shapes.");
    world.step(1.0F / 60.0F);
}

TEST_F(SmallBackend2DTest, WorksOutWhatFollowsFromTheBodies) {
    small->add(false, false);
    PhysicsWorld2D world = createWorld();
    const float quarter = 1.5707964F;
    Body2D body = world.addBody({.shape = circle(), .position = {100.0F, 50.0F}, .rotation = quarter, .linearVelocity = {3.0F, 0.0F}, .angularVelocity = 2.0F, .fastRotation = true});

    const Simulation2D& simulation = world.getSimulation();
    const math::Vec2 placed = simulation.toWorldPoint(body.getId(), {10.0F, 0.0F});
    EXPECT_NEAR(placed.x, 100.0F, 1e-4F);
    EXPECT_NEAR(placed.y, 60.0F, 1e-4F);
    EXPECT_NEAR(simulation.toLocalPoint(body.getId(), placed).x, 10.0F, 1e-4F);
    EXPECT_NEAR(simulation.toWorldVector(body.getId(), {10.0F, 0.0F}).y, 10.0F, 1e-4F);
    EXPECT_EQ(body.getVelocityAt({100.0F, 60.0F}), math::Vec2(3.0F - 20.0F, 0.0F));
    EXPECT_TRUE(simulation.hasFastRotation(body.getId()));

    body.setAwake(false);
    EXPECT_EQ(world.getActiveBodyCount(), 0U);
    world.wakeAll();
    EXPECT_EQ(world.getActiveBodyCount(), 1U);
}

} // namespace haylen::physics2d
