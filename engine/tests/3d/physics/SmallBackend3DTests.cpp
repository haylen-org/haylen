#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "haylen/3d/physics/Backend3DProvider.hpp"
#include "haylen/3d/physics/Backends3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ForceField3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/3d/physics/PhysicsCapabilities3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/test/FakePhysics3DShape3D.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::physics3d {

// A backend of a plugin that writes only what every backend has, so everything else depends on the capabilities that it names.
class SmallBackend3DTest : public ::testing::Test {
  protected:
    // Holds one body, which never moves by itself.
    class SmallSimulation final : public Simulation3DProvider {
      public:
        SmallSimulation() : Simulation3DProvider(this) {}

        [[nodiscard]] Simulation3DClient::StepReport step(float) noexcept override {
            return {};
        }
        void readEvents(HaylenSink) noexcept override {}
        void configure(const Simulation3DClient::Settings&) override {}
        [[nodiscard]] Simulation3DClient::Stats getStats() noexcept override {
            return {.bodies = alive ? 1 : 0};
        }
        [[nodiscard]] HaylenHandle addBody(const Simulation3DClient::BodyOptions& options) override {
            place = {.position = options.position, .rotation = options.rotation};
            velocity = options.linearVelocity;
            spin = options.angularVelocity;
            shape = options.shape;
            alive = true;
            return kBody;
        }
        void removeBody(HaylenHandle) noexcept override {
            alive = false;
        }
        [[nodiscard]] bool isBodyValid(HaylenHandle body) noexcept override {
            return alive && body == kBody;
        }
        [[nodiscard]] Simulation3DClient::BodyOwner getBodyOwner(HaylenHandle) noexcept override {
            return Simulation3DClient::BodyOwner::World;
        }
        void setBodyOwner(HaylenHandle, Simulation3DClient::BodyOwner) noexcept override {}
        [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle) noexcept override {
            return 0;
        }
        [[nodiscard]] Simulation3DClient::BodyType getBodyType(HaylenHandle) noexcept override {
            return Simulation3DClient::BodyType::Dynamic;
        }
        void setBodyType(HaylenHandle, Simulation3DClient::BodyType) noexcept override {}
        [[nodiscard]] BodyTransform3D getBodyTransform(HaylenHandle) noexcept override {
            return place;
        }
        void setBodyTransform(HaylenHandle, const BodyTransform3D& value) override {
            place = value;
        }
        void moveBody(HaylenHandle, const BodyTransform3D&, float) override {}
        void readBodyTransforms(std::span<const HaylenHandle>, varn_dataview*) noexcept override {}
        void writeBodyTransforms(std::span<const HaylenHandle>, varn_dataview*) noexcept override {}
        [[nodiscard]] math::Vec3 getBodyVector(HaylenHandle, Simulation3DClient::BodyVector which) noexcept override {
            if (which == Simulation3DClient::BodyVector::LinearVelocity) {
                return velocity;
            }

            return which == Simulation3DClient::BodyVector::AngularVelocity ? spin : place.position;
        }
        void setBodyVector(HaylenHandle, Simulation3DClient::BodyVector, math::Vec3) noexcept override {}
        [[nodiscard]] float getBodyValue(HaylenHandle, Simulation3DClient::BodyValue) noexcept override {
            return 1.0F;
        }
        void setBodyValue(HaylenHandle, Simulation3DClient::BodyValue, float) noexcept override {}
        [[nodiscard]] bool hasBodyFlag(HaylenHandle, Simulation3DClient::BodyFlag) noexcept override {
            return true;
        }
        void enableBodyFlag(HaylenHandle, Simulation3DClient::BodyFlag) noexcept override {}
        void disableBodyFlag(HaylenHandle, Simulation3DClient::BodyFlag) noexcept override {}
        void resetMass(HaylenHandle) noexcept override {}
        void pushBody(HaylenHandle, const Simulation3DClient::Push&) override {}
        [[nodiscard]] math::Box3D getBodyBounds(HaylenHandle) noexcept override {
            return {};
        }
        [[nodiscard]] Simulation3DClient::Events getBodyEvents(HaylenHandle) noexcept override {
            return {};
        }
        void setBodyEvents(HaylenHandle, const Simulation3DClient::Events&) override {}
        [[nodiscard]] Simulation3DClient::Filter getBodyFilter(HaylenHandle) noexcept override {
            return {};
        }
        void setBodyFilter(HaylenHandle, const Simulation3DClient::Filter&) override {}
        [[nodiscard]] Shape3DClient getBodyShape(HaylenHandle) override {
            return shape;
        }
        void setBodyShape(HaylenHandle, Shape3DClient, const Simulation3DClient::ShapeChange&) override {}
        void collectActiveBodies(HaylenSink) noexcept override {}
        void collectBodies(HaylenSink) noexcept override {}
        [[nodiscard]] math::Box3D getBounds() noexcept override {
            return {};
        }
        void release() noexcept override {
            delete this;
        }

      private:
        static constexpr HaylenHandle kBody = 1;

        BodyTransform3D place;
        math::Vec3 velocity;
        math::Vec3 spin;
        Shape3DClient shape;
        bool alive = false;
    };

    class SmallBackend final : public Backend3DProvider {
      public:
        // The one shape of the backend has a volume, as a dynamic body needs.
        SmallBackend() : Backend3DProvider(this) {
            shape.answers.getFacts = [] { return Shape3DClient::Facts{.volume = 1.0F, .mass = 1.0F, .solid = true}; };
        }

        [[nodiscard]] std::string_view getName() noexcept override {
            return "small";
        }
        [[nodiscard]] PhysicsCapabilities3D getCapabilities() noexcept override {
            return named;
        }
        [[nodiscard]] Simulation3DClient createSimulation(const Simulation3DClient::Settings&) override {
            return (new SmallSimulation())->getClient();
        }
        [[nodiscard]] Shape3DClient createShape(const Backend3DClient::ShapeSettings&) override {
            return shape.getClient();
        }

        PhysicsCapabilities3D named;

      private:
        test::FakePhysics3DShape3D shape;
    };

    class SmallPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.small");
            definition.setName("Small");
            definition.require(Backends3DClient::kName, backendsObject);
        }

        void add(const PhysicsCapabilities3D& named) {
            backend.named = named;
            static_cast<void>(Backends3DClient(backendsObject).add(backend.getClient(), getOwner()));
        }

      private:
        HaylenObject backendsObject{};
        SmallBackend backend;
    };

    [[nodiscard]] std::shared_ptr<Backend3D> getBackend() {
        return fixture.engine().getService<Physics3DPlugin>().getBackends().get("small");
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

    SmallPlugin* small = nullptr;
    // clang-format off
    test::EngineFixture fixture{{}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        auto plugin = std::make_unique<SmallPlugin>();
        small = plugin.get();
        set.add(std::move(plugin));
    })};
    // clang-format on
};

// The backend shows the function that makes templates of soft bodies as it is added, and those of a simulation once it makes the first one.
TEST_F(SmallBackend3DTest, RefusesABackendWhoseFunctionsDoNotMatchItsCapabilities) {
    PhysicsCapabilities3D named;
    named.softBodies = true;
    EXPECT_EQ(failureOf(HAYLEN_RESULT_INVALID, [&] { small->add(named); }), "The 3D physics backend \"small\" names the capability \"softBodies\", and its table lacks the function \"createSoftBodyShape\". Write the function, or leave the capability unnamed.");

    named = {};
    named.joints = true;
    small->add(named);
    EXPECT_EQ(failureOf(HAYLEN_RESULT_FAILED, [this] { const PhysicsWorld3D world({}, getBackend()); }), "The 3D physics backend \"small\" names the capability \"joints\", and its simulation lacks the function \"addJoint\". Write the function, or leave the capability unnamed.");
}

// An option that needs a capability asks for it as a call does, and a helper of a world fails as it is made, not in the next step.
TEST_F(SmallBackend3DTest, AnswersUnsupportedForWhatItsCapabilitiesLeaveOut) {
    small->add({});
    PhysicsWorld3D world({}, getBackend());
    EXPECT_FALSE(world.getCapabilities().joints);
    const std::shared_ptr<const CollisionShape3D> ball = getBackend()->createShape({.geometry = CollisionShape3D::Sphere{.radius = 0.5F}});
    const Body3D body = world.addBody({.shape = ball, .linearVelocity = {1.0F, 0.0F, 0.0F}, .angularVelocity = {0.0F, 0.0F, 2.0F}});

    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(world.addJoint(Joint3D::Type::Point, body, std::nullopt, {})); }), "The 3D physics backend \"small\" simulates no joints.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(world.raycast(math::Ray3D{{}, {1.0F, 0.0F, 0.0F}, 10.0F})); }), "The 3D physics backend \"small\" casts no rays.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(world.addBody({.shape = ball, .motionQuality = Body3D::MotionQuality::LinearCast})); }), "The 3D physics backend \"small\" sweeps no fast body along its way.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { const ForceField3D field(world, {.radius = 5.0F}); }), "The 3D physics backend \"small\" casts and overlaps no shapes.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(getBackend()->createSoftBodyShape(SoftBodyShape3D::Settings{.vertices = {{}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, .faces = {{0, 1, 2}}})); }), "The 3D physics backend \"small\" simulates no soft bodies.");

    static_cast<void>(world.step(1.0F / 60.0F));
    EXPECT_EQ(body.getVelocityAt({0.0F, 1.0F, 0.0F}), math::Vec3(-1.0F, 0.0F, 0.0F));
}

} // namespace haylen::physics3d
