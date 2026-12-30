#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/Backend3D.hpp"
#include "haylen/3d/physics/BackendRegistry3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Simulation3D.hpp"
#include "haylen/3d/physics/SoftBody3D.hpp"
#include "haylen/3d/physics/SoftBodyShape3D.hpp"
#include "haylen/core/LifetimeSource.hpp"

namespace haylen::physics3d {

class BackendRegistry3DTest : public ::testing::Test {
  protected:
    // What a backend of a plugin saw of the worlds that it simulates.
    struct Record {
        int simulations = 0;
        int steps = 0;
        int configurations = 0;
        WorldSettings3D settings;
    };

    // A backend that a plugin registers, which records every call that reaches it.
    class RecordingBackend final : public Backend3D {
      public:
        RecordingBackend(std::string_view backendName, std::shared_ptr<Record> recorded) : name(backendName), record(std::move(recorded)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return name;
        }

        [[nodiscard]] std::unique_ptr<Simulation3D> createSimulation(const WorldSettings3D& settings, core::JobSystem*) override {
            ++record->simulations;
            record->settings = settings;
            return std::make_unique<RecordingSimulation>(record);
        }

      protected:
        [[nodiscard]] std::shared_ptr<const CollisionShape3D> buildShape(const CollisionShape3D::Settings&) const override {
            throw std::logic_error("The recording backend makes no shapes.");
        }
        [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> buildSoftBodyShape(const SoftBodyShape3D::Settings&) const override {
            throw std::logic_error("The recording backend makes no shapes.");
        }

      private:
        class RecordingSimulation final : public Simulation3D {
          public:
            explicit RecordingSimulation(std::shared_ptr<Record> recorded) : record(std::move(recorded)) {}

            [[nodiscard]] StepReport step(float) override {
                ++record->steps;
                return {.bodyPairsFull = true};
            }
            void configure(const WorldSettings3D& settings) override {
                ++record->configurations;
                record->settings = settings;
            }
            [[nodiscard]] WorldStats3D getStats() const override {
                return {.bodies = record->steps};
            }
            void debugDraw(const debug::DebugDrawClient&) override {}
            void shiftOrigin(math::Vec3) override {}
            [[nodiscard]] std::uint64_t computeStateHash() const override {
                return static_cast<std::uint64_t>(record->steps);
            }
            void saveState(std::vector<std::byte>& bytes) const override {
                const std::span<const std::byte> steps = std::as_bytes(std::span(&record->steps, 1));
                bytes.insert(bytes.end(), steps.begin(), steps.end());
            }
            [[nodiscard]] bool restoreState(std::span<const std::byte> bytes) override {
                if (bytes.size() != sizeof(record->steps)) {
                    return false;
                }

                std::memcpy(&record->steps, bytes.data(), bytes.size());
                return true;
            }
            [[nodiscard]] std::uint64_t computeLayoutHash() const override {
                return 0;
            }

            // The worlds of these tests hold no bodies, so every call about one is a defect of the world.
            [[nodiscard]] std::optional<BodyId> addBody(const Body3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            void removeBody(BodyId) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool isBodyValid(BodyId) const noexcept override {
                return false;
            }
            [[nodiscard]] BodyOwner getBodyOwner(BodyId) const noexcept override {
                return BodyOwner::World;
            }
            void setBodyOwner(BodyId, BodyOwner) override {}
            [[nodiscard]] std::size_t getBodySlot(BodyId) const noexcept override {
                return 0;
            }
            [[nodiscard]] Body3D::Type getBodyType(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyType(BodyId, Body3D::Type) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Body3D::MotionQuality getMotionQuality(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setMotionQuality(BodyId, Body3D::MotionQuality) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Body3D::MotionLocks getMotionLocks(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setMotionLocks(BodyId, const Body3D::MotionLocks&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Body3D::Transform getBodyTransform(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyTransform(BodyId, const Body3D::Transform&) override {
                throw std::logic_error(kNoBodies);
            }
            void moveBody(BodyId, const Body3D::Transform&, float) override {
                throw std::logic_error(kNoBodies);
            }
            void readBodyTransforms(std::span<const BodyId>, std::span<float>) const override {
                throw std::logic_error(kNoBodies);
            }
            void writeBodyTransforms(std::span<const BodyId>, std::span<const float>) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Vec3 getBodyVector(BodyId, Body3D::Vector) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyVector(BodyId, Body3D::Vector, math::Vec3) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] float getBodyValue(BodyId, Body3D::Value) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyValue(BodyId, Body3D::Value, float) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool hasBodyFlag(BodyId, Body3D::Flag) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyFlag(BodyId, Body3D::Flag, bool) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Body3D::CombineRule getCombineRule(BodyId, Body3D::Material) const override {
                throw std::logic_error(kNoBodies);
            }
            void setCombineRule(BodyId, Body3D::Material, Body3D::CombineRule) override {
                throw std::logic_error(kNoBodies);
            }
            void resetMass(BodyId) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Vec3 getVelocityAt(BodyId, math::Vec3) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Mat3 getBodyInverseInertia(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void pushBody(BodyId, Body3D::Push, math::Vec3, std::optional<math::Vec3>, bool) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Box3D getBodyBounds(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::shared_ptr<const CollisionShape3D> getBodyShape(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyShape(BodyId, const std::shared_ptr<const CollisionShape3D>&, const std::optional<math::Box3D>&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::size_t getChildCount(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            std::size_t addChild(BodyId, const CollisionShape3D::Child&) override {
                throw std::logic_error(kNoBodies);
            }
            void removeChild(BodyId, std::size_t) override {
                throw std::logic_error(kNoBodies);
            }
            void setChildTransform(BodyId, std::size_t, const Body3D::Transform&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::optional<SoftBodyId> addSoftBody(const SoftBody3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            void destroySoftBody(SoftBodyId) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool isSoftBodyValid(SoftBodyId) const noexcept override {
                return false;
            }
            [[nodiscard]] std::shared_ptr<const SoftBodyShape3D> getSoftBodyShape(SoftBodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Box3D getSoftBodyBounds(SoftBodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool isSoftBodyAwake(SoftBodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setSoftBodyAwake(SoftBodyId, bool) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] int getSoftBodyIterations(SoftBodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setSoftBodyIterations(SoftBodyId, int) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] float getSoftBodyValue(SoftBodyId, SoftBody3D::Value) const override {
                throw std::logic_error(kNoBodies);
            }
            void setSoftBodyValue(SoftBodyId, SoftBody3D::Value, float) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] CollisionFilter3D getSoftBodyFilter(SoftBodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setSoftBodyFilter(SoftBodyId, const CollisionFilter3D&) override {
                throw std::logic_error(kNoBodies);
            }
            void readSoftBodyVertices(SoftBodyId, SoftBody3D::VertexData, std::span<float>) const override {
                throw std::logic_error(kNoBodies);
            }
            void writeSoftBodyVelocities(SoftBodyId, std::span<const float>) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool isSoftBodyVertexPinned(SoftBodyId, std::uint32_t) const override {
                throw std::logic_error(kNoBodies);
            }
            void setSoftBodyVertexPinned(SoftBodyId, std::uint32_t, bool) override {
                throw std::logic_error(kNoBodies);
            }
            void moveSoftBodyVertex(SoftBodyId, std::uint32_t, math::Vec3, float) override {
                throw std::logic_error(kNoBodies);
            }
            void blowSoftBody(SoftBodyId, math::Vec3, float, bool, float) override {
                throw std::logic_error(kNoBodies);
            }
            void skinSoftBody(SoftBodyId, std::span<const math::Mat4>, bool) override {
                throw std::logic_error(kNoBodies);
            }
            void collectSoftBodies(const math::Box3D&, std::uint32_t, std::vector<SoftBodyId>& ids) const override {
                ids.clear();
            }
            void collectActiveBodies(std::vector<BodyId>& ids) const override {
                ids.clear();
            }
            void collectBodies(std::vector<BodyId>& ids) const override {
                ids.clear();
            }
            void collectJoints(std::vector<JointId>& ids) const override {
                ids.clear();
            }
            [[nodiscard]] std::span<const Event> getEvents() const noexcept override {
                return {};
            }
            void setContactHandler(ContactHandler*) override {}
            [[nodiscard]] std::unique_ptr<CharacterMotion3D> createCharacter(const Character3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::unique_ptr<RigidCharacterMotion3D> createRigidCharacter(const RigidCharacter3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::unique_ptr<WheeledVehicleMotion3D> createWheeledVehicle(BodyId, const WheeledVehicle3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::unique_ptr<TrackedVehicleMotion3D> createTrackedVehicle(BodyId, const TrackedVehicle3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            bool applyBuoyancy(BodyId, const Body3D::Water&, math::Vec3, float, bool) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Forces takeBodyForces(BodyId) override {
                throw std::logic_error(kNoBodies);
            }
            void addIgnoredPair(BodyId, BodyId) override {
                throw std::logic_error(kNoBodies);
            }
            void removeIgnoredPair(BodyId, BodyId) override {
                throw std::logic_error(kNoBodies);
            }
            void readJointRows(BodyId, std::vector<JointRow>&) const override {
                throw std::logic_error(kNoBodies);
            }
            void markJointSolved(JointId, const Forces&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Body3D::Events getBodyEvents(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyEvents(BodyId, const Body3D::Events&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Box3D getBounds() const override {
                return {.min = {1.0F, 1.0F, 1.0F}, .max = {}};
            }
            [[nodiscard]] std::optional<Hit> castRay(const math::Ray3D&, Collect, const QueryFilter&) const override {
                return std::nullopt;
            }
            void castRayAll(const math::Ray3D&, const QueryFilter&, std::vector<Hit>& hits) const override {
                hits.clear();
            }
            [[nodiscard]] std::optional<Hit> castShape(const CollisionShape3D&, const Body3D::Transform&, math::Vec3, Collect, const QueryFilter&) const override {
                return std::nullopt;
            }
            void castShapeAll(const CollisionShape3D&, const Body3D::Transform&, math::Vec3, const QueryFilter&, std::vector<Hit>& hits) const override {
                hits.clear();
            }
            void collideShape(const CollisionShape3D&, const Body3D::Transform&, const QueryFilter&, std::vector<Hit>& hits) const override {
                hits.clear();
            }
            void collideContacts(const CollisionShape3D&, const Body3D::Transform&, const QueryFilter&, std::vector<Hit>& hits) const override {
                hits.clear();
            }
            void queryPoint(math::Vec3, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void querySphere(const math::Sphere3D&, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void queryBox(const math::Box3D&, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            [[nodiscard]] CollisionFilter3D getBodyFilter(BodyId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setBodyFilter(BodyId, const CollisionFilter3D&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] JointId addJoint(Joint3D::Type, BodyId, std::optional<BodyId>, const Joint3D::Options&) override {
                throw std::logic_error(kNoBodies);
            }
            void removeJoint(JointId) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Joint3D::Type getJointType(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool isJointEnabled(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setJointEnabled(JointId, bool) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] int getJointPriority(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setJointPriority(JointId, int) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Joint3D::Load getJointLoad(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] float getJointValue(JointId, Joint3D::Value) const override {
                throw std::logic_error(kNoBodies);
            }
            void setJointValue(JointId, Joint3D::Value, float) override {
                throw std::logic_error(kNoBodies);
            }
            void setJointLimits(JointId, float, float) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Joint3D::Spring getLimitSpring(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setLimitSpring(JointId, const Joint3D::Spring&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Joint3D::Motor getJointMotor(JointId, Joint3D::MotorSlot) const override {
                throw std::logic_error(kNoBodies);
            }
            void setJointMotor(JointId, Joint3D::MotorSlot, const Joint3D::Motor&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Quat getTargetRotation(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setTargetRotation(JointId, const math::Quat&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] math::Vec3 getTargetAngularVelocity(JointId) const override {
                throw std::logic_error(kNoBodies);
            }
            void setTargetAngularVelocity(JointId, math::Vec3) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] Joint3D::AxisSettings getJointAxis(JointId, Joint3D::Axis) const override {
                throw std::logic_error(kNoBodies);
            }
            void setJointAxis(JointId, Joint3D::Axis, const Joint3D::AxisSettings&) override {
                throw std::logic_error(kNoBodies);
            }
            [[nodiscard]] bool isJointValid(JointId) const noexcept override {
                return false;
            }

          private:
            static constexpr const char* kNoBodies = "The recording backend holds no bodies.";

            std::shared_ptr<Record> record;
        };

        std::string name;
        std::shared_ptr<Record> record;
    };

    std::shared_ptr<Record> record = std::make_shared<Record>();
};

TEST_F(BackendRegistry3DTest, NamesTheBackendsOf3DPhysicsInItsSentences) {
    BackendRegistry3D registry;
    try {
        static_cast<void>(registry.getSelected());
        FAIL() << "An empty registry selected a backend.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "No 3D physics backend runs, so no 3D world can start. Take \"haylen.physics3d.jolt\" out of \"engine.remove\" in \"haylen.json\", or add a plugin with a backend of its own.");
    }

    registry.choose("acme");
    registry.add(std::make_shared<jolt::Backend3D>(), {});
    try {
        static_cast<void>(registry.getSelected());
        FAIL() << "A backend that the app did not choose was selected.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 3D physics backend \"acme\" that new worlds take is not registered. The registered backends are \"jolt\".");
    }
}

TEST_F(BackendRegistry3DTest, AWorldKeepsItsBackendAfterTheOwnerOfTheBackendEnds) {
    EXPECT_THROW(PhysicsWorld3D({}, nullptr), std::invalid_argument);

    core::LifetimeSource owner;
    BackendRegistry3D registry;
    registry.add(std::make_shared<RecordingBackend>("acme", record), owner.getLifetime());
    PhysicsWorld3D world({}, registry.getSelected());
    owner.end();
    EXPECT_THROW(static_cast<void>(registry.getSelected()), std::invalid_argument);

    world.step(1.0F / 60.0F);
    EXPECT_EQ(world.getBackendName(), "acme");
    EXPECT_EQ(record->steps, 1);
}

// The world keeps the same contract with every backend: it checks the values before they reach the backend and reports what the backend found.
TEST_F(BackendRegistry3DTest, GivesTheBackendOfAPluginOnlyCheckedValues) {
    const auto backend = std::make_shared<RecordingBackend>("acme", record);
    PhysicsWorld3D world(WorldSettings3D{.velocitySteps = 6}, backend);
    EXPECT_EQ(world.getBackendName(), "acme");
    EXPECT_EQ(record->simulations, 1);
    EXPECT_EQ(record->settings.velocitySteps, 6);

    EXPECT_THROW(world.setVelocitySteps(0), std::invalid_argument);
    EXPECT_THROW(world.step(-1.0F), std::invalid_argument);
    EXPECT_EQ(record->configurations, 0);
    EXPECT_EQ(record->steps, 0);

    world.setRestitutionThreshold(2.0F);
    world.step(1.0F / 60.0F);
    world.step(1.0F / 60.0F);
    EXPECT_EQ(record->configurations, 1);
    EXPECT_EQ(record->settings.restitutionThreshold, 2.0F);
    EXPECT_EQ(world.getStats().bodies, 2);
    EXPECT_EQ(world.computeStateHash(), 2U);

    world.destroy();
    EXPECT_THROW(world.step(1.0F / 60.0F), std::logic_error);
    EXPECT_EQ(record->steps, 2);
}

} // namespace haylen::physics3d
