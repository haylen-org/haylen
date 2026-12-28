#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Backend2D.hpp"
#include "haylen/2d/physics/BackendRegistry2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/World.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::physics2d {

class BackendRegistry2DTest : public ::testing::Test {
  protected:
    // What a backend of a plugin saw of the worlds that it simulates.
    struct Record {
        int simulations = 0;
        int steps = 0;
        int configurations = 0;
        WorldSettings2D settings;
        float friction = 0.0F;
    };

    // A backend that a plugin registers, which records every call that reaches it and makes the first two bodies of a world touch in every step.
    class RecordingBackend final : public Backend2D {
      public:
        RecordingBackend(std::string_view backendName, std::shared_ptr<Record> recorded) : name(backendName), record(std::move(recorded)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return name;
        }

        [[nodiscard]] std::unique_ptr<Simulation2D> createSimulation(const WorldSettings2D& settings, core::JobSystem*) override {
            ++record->simulations;
            record->settings = settings;
            return std::make_unique<RecordingSimulation>(record);
        }

      private:
        class RecordingSimulation final : public Simulation2D {
          public:
            explicit RecordingSimulation(std::shared_ptr<Record> recorded) : record(std::move(recorded)) {}

            // The contact of the first two bodies asks the handler, which may refuse it or change its material, and begins when the handler takes it.
            void step(float) override {
                ++record->steps;
                begins.clear();
                if (transforms.size() < 2) {
                    return;
                }

                const Contact contact{.first = 1, .second = 2, .normal = {0.0F, -1.0F}, .speed = 3.0F};
                if (handler != nullptr && !handler->validate(contact.first, contact.second)) {
                    return;
                }

                ContactListener2D::Settings material{.friction = 0.6F};
                if (handler != nullptr) {
                    handler->adjust(contact, material);
                }

                record->friction = material.friction;
                begins.push_back(contact);
            }
            void readEvents(Event kind, std::vector<Contact>& contacts) const override {
                contacts.clear();
                if (kind == Event::ContactBegin) {
                    contacts = begins;
                }
            }
            [[nodiscard]] std::span<const Break> getJointBreaks() const noexcept override {
                return {};
            }
            void readMoves(std::vector<Move>& moves) const override {
                moves.clear();
            }
            void setContactHandler(ContactHandler* value) override {
                handler = value;
            }
            void configure(const WorldSettings2D& settings) override {
                ++record->configurations;
                record->settings = settings;
            }
            [[nodiscard]] WorldSettings2D getSettings() const override {
                return record->settings;
            }
            void wakeAll() override {}
            [[nodiscard]] WorldStats2D getStats() const override {
                return {.bodies = static_cast<int>(transforms.size())};
            }
            [[nodiscard]] std::size_t getActiveBodyCount() const override {
                return transforms.size();
            }
            void drawDebug(const debug::DebugDrawClient&) const override {}
            [[nodiscard]] std::uint64_t computeStateHash() const override {
                return static_cast<std::uint64_t>(record->steps);
            }
            void collectBodies(std::vector<BodyId>&) const override {
                throw std::logic_error(kUnused);
            }
            void saveState(std::vector<std::byte>&) const override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool restoreState(std::span<const std::byte>) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] std::uint64_t computeLayoutHash() const override {
                throw std::logic_error(kUnused);
            }

            [[nodiscard]] BodyId addBody(const Body2D::Options& options) override {
                transforms.push_back({.position = options.position, .rotation = options.rotation});
                shapes.push_back({.shape = options.shape, .material = options.material, .filter = options.filter, .sensor = options.sensor, .events = options.events});
                return transforms.size();
            }
            void destroyBody(BodyId) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool isBodyValid(BodyId id) const noexcept override {
                return id >= 1 && id <= transforms.size();
            }
            [[nodiscard]] std::size_t getBodySlot(BodyId id) const noexcept override {
                return static_cast<std::size_t>(id - 1);
            }
            [[nodiscard]] Body2D::Type getBodyType(BodyId) const override {
                return Body2D::Type::Dynamic;
            }
            void setBodyType(BodyId, Body2D::Type) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] Body2D::Transform getBodyTransform(BodyId id) const override {
                return transforms[getBodySlot(id)];
            }
            void setBodyTransform(BodyId id, const Body2D::Transform& value) override {
                transforms[getBodySlot(id)] = value;
            }
            void moveBody(BodyId, const Body2D::Transform&, float) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] math::Vec2 getBodyVector(BodyId, BodyVector) const override {
                throw std::logic_error(kUnused);
            }
            void setBodyLinearVelocity(BodyId, math::Vec2) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] float getBodyValue(BodyId, BodyValue) const override {
                throw std::logic_error(kUnused);
            }
            void setBodyValue(BodyId, BodyValue, float) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool hasBodyFlag(BodyId, BodyFlag) const override {
                throw std::logic_error(kUnused);
            }
            void setBodyFlag(BodyId, BodyFlag, bool) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool hasFastRotation(BodyId) const override {
                return false;
            }
            [[nodiscard]] Body2D::MotionLocks getMotionLocks(BodyId) const override {
                throw std::logic_error(kUnused);
            }
            void setMotionLocks(BodyId, const Body2D::MotionLocks&) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] Body2D::MassData getMassData(BodyId) const override {
                throw std::logic_error(kUnused);
            }
            void setMassData(BodyId, const Body2D::MassData&) override {
                throw std::logic_error(kUnused);
            }
            void resetMass(BodyId) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] math::Vec2 getVelocityAt(BodyId, math::Vec2) const override {
                throw std::logic_error(kUnused);
            }
            void pushBody(BodyId, Push, math::Vec2, std::optional<math::Vec2>, bool) override {
                throw std::logic_error(kUnused);
            }
            void turnBody(BodyId, Push, float, bool) override {
                throw std::logic_error(kUnused);
            }
            void setDroppingThrough(BodyId, float) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool isDroppingThrough(BodyId) const override {
                return false;
            }
            [[nodiscard]] const BodyShape& getBodyShape(BodyId id) const override {
                return shapes[getBodySlot(id)];
            }
            void setBodyShape(BodyId, const BodyShape&) override {
                throw std::logic_error(kUnused);
            }
            void addChild(BodyId, const std::shared_ptr<const CollisionShape2D>&) override {
                throw std::logic_error(kUnused);
            }
            void removeChild(BodyId, const std::shared_ptr<const CollisionShape2D>&, std::size_t) override {
                throw std::logic_error(kUnused);
            }
            void collectOverlaps(BodyId, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            [[nodiscard]] math::Rect2D getBodyBounds(BodyId) const override {
                throw std::logic_error(kUnused);
            }
            void readBodyContacts(BodyId, std::vector<Contact>& contacts) const override {
                contacts.clear();
            }
            [[nodiscard]] bool isTouching(BodyId) const override {
                return !begins.empty();
            }
            [[nodiscard]] std::vector<Body2D::Outline> getBodyOutlines(BodyId) const override {
                return {};
            }
            void readParts(BodyId, Space, std::vector<Part>& parts) const override {
                parts.clear();
            }
            void overlapParts(const math::Rect2D&, Space, std::vector<Part>& parts) const override {
                parts.clear();
            }
            void applyWind(PartId, math::Vec2, float, float, bool) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] std::optional<math::Vec2> getClosestPoint(BodyId, math::Vec2) const override {
                return std::nullopt;
            }
            [[nodiscard]] bool isSolidPolygon(std::span<const math::Vec2>) const override {
                return true;
            }
            [[nodiscard]] math::Vec2 toWorldPoint(BodyId, math::Vec2) const override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] math::Vec2 toLocalPoint(BodyId, math::Vec2) const override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] math::Vec2 toWorldVector(BodyId, math::Vec2) const override {
                throw std::logic_error(kUnused);
            }

            [[nodiscard]] JointId addJoint(Joint2D::Type, BodyId, std::optional<BodyId>, const Joint2D::Options&) override {
                throw std::logic_error(kUnused);
            }
            void destroyJoint(JointId) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool isJointValid(JointId) const noexcept override {
                return false;
            }
            [[nodiscard]] Joint2D::Type getJointType(JointId) const override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId) const override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] bool isJointEnabled(JointId) const override {
                throw std::logic_error(kUnused);
            }
            void setJointEnabled(JointId, bool) override {
                throw std::logic_error(kUnused);
            }
            void collectBodyJoints(BodyId, std::vector<JointId>& joints) const override {
                joints.clear();
            }
            [[nodiscard]] float getJointValue(JointId, JointValue) const override {
                throw std::logic_error(kUnused);
            }
            void setJointValue(JointId, JointValue, float) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] math::Vec2 getJointVector(JointId, JointVector) const override {
                throw std::logic_error(kUnused);
            }
            void setJointVector(JointId, JointVector, math::Vec2) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] Joint2D::Load getJointLoad(JointId) const override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] Joint2D::Spring getConstraintSpring(JointId) const override {
                throw std::logic_error(kUnused);
            }
            void setConstraintSpring(JointId, const Joint2D::Spring&) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] Joint2D::Spring getJointSpring(JointId) const override {
                throw std::logic_error(kUnused);
            }
            void setJointSpring(JointId, const Joint2D::Spring&) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] Joint2D::Motor getJointMotor(JointId) const override {
                throw std::logic_error(kUnused);
            }
            void setJointMotor(JointId, const Joint2D::Motor&) override {
                throw std::logic_error(kUnused);
            }
            void setJointLimits(JointId, float, float) override {
                throw std::logic_error(kUnused);
            }
            [[nodiscard]] std::unique_ptr<CharacterMotion2D> createCharacter(BodyId, const Character2D::Options&) override {
                throw std::logic_error(kUnused);
            }

            [[nodiscard]] std::optional<Hit> castRay(const math::Ray2D&, Collect, const QueryFilter&) const override {
                return std::nullopt;
            }
            void castRayAll(const math::Ray2D&, const QueryFilter&, std::vector<Hit>& hits) const override {
                hits.clear();
            }
            [[nodiscard]] std::optional<Hit> castShape(const CollisionShape2D&, const Body2D::Transform&, math::Vec2, Collect, const QueryFilter&) const override {
                return std::nullopt;
            }
            void castShapeAll(const CollisionShape2D&, const Body2D::Transform&, math::Vec2, const QueryFilter&, std::vector<Hit>& hits) const override {
                hits.clear();
            }
            void overlapShape(const CollisionShape2D&, const Body2D::Transform&, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void queryPoint(math::Vec2, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void queryCircle(const math::Circle2D&, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void queryRect(const math::Rect2D&, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void pick(math::Vec2, float, const QueryFilter&, std::vector<BodyId>& bodies) const override {
                bodies.clear();
            }
            void findBodies(math::Vec2, float, std::uint32_t, BodyId, std::vector<Nearby>& found) const override {
                found.clear();
            }
            [[nodiscard]] std::optional<BodyId> castLine(math::Vec2, math::Vec2, std::uint32_t, BodyId, BodyId) const override {
                return std::nullopt;
            }
            [[nodiscard]] std::uint32_t getBodyCategory(BodyId) const override {
                return 0;
            }

          private:
            static constexpr const char* kUnused = "The recording backend answers only what these tests ask of it.";

            std::shared_ptr<Record> record;
            ContactHandler* handler = nullptr;
            std::vector<Body2D::Transform> transforms;
            std::vector<BodyShape> shapes;
            std::vector<Contact> begins;
        };

        std::string name;
        std::shared_ptr<Record> record;
    };

    // A listener of a plugin that keeps the bodies of one pair apart while it refuses them and makes the contacts it lets through slippery.
    class IceListener final : public ContactListener2D {
      public:
        [[nodiscard]] bool validate(const Body2D& first, const Body2D& second) override {
            ++validations;
            return !refusing || !(first == refused || second == refused);
        }

        void adjust(const ContactEvent2D& contact, Settings& settings) override {
            adjusted.push_back(contact);
            settings.friction = 0.0F;
        }

        Body2D refused;
        bool refusing = false;
        int validations = 0;
        std::vector<ContactEvent2D> adjusted;
    };

    std::shared_ptr<Record> record = std::make_shared<Record>();
};

TEST_F(BackendRegistry2DTest, SelectsTheFirstBackendUntilAnotherIsSelected) {
    BackendRegistry2D registry;
    EXPECT_THROW(static_cast<void>(registry.getSelected()), std::logic_error);

    registry.add(std::make_unique<box2d::Backend2D>());
    registry.add(std::make_unique<RecordingBackend>("acme", record));
    EXPECT_EQ(registry.getSelected().getName(), "box2d");
    EXPECT_EQ(registry.getNames(), (std::vector<std::string>{"acme", "box2d"}));

    registry.select("acme");
    EXPECT_EQ(registry.getSelected().getName(), "acme");
    EXPECT_EQ(registry.get("box2d").getName(), "box2d");
    EXPECT_TRUE(registry.contains("box2d"));
    EXPECT_FALSE(registry.contains("other"));
}

TEST_F(BackendRegistry2DTest, RefusesASecondBackendOfOneNameAndAnUnknownName) {
    BackendRegistry2D registry;
    registry.add(std::make_unique<box2d::Backend2D>());
    try {
        registry.add(std::make_unique<box2d::Backend2D>());
        FAIL() << "A second backend of one name was registered.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "A 2D physics backend named \"box2d\" is registered already.");
    }

    try {
        registry.select("acme");
        FAIL() << "An unknown backend was selected.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "No 2D physics backend is named \"acme\". The registered backends are \"box2d\".");
    }

    EXPECT_THROW(static_cast<void>(registry.get("acme")), std::invalid_argument);
}

TEST_F(BackendRegistry2DTest, GivesNewWorldsTheChosenBackendOnceItIsAddedAndNoOtherOnceItLeaves) {
    BackendRegistry2D registry;
    registry.choose("acme");
    registry.add(std::make_unique<box2d::Backend2D>());
    try {
        static_cast<void>(registry.getSelected());
        FAIL() << "A backend that the app did not choose was selected.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 2D physics backend \"acme\" that new worlds take is not registered. The registered backends are \"box2d\".");
    }

    registry.add(std::make_unique<RecordingBackend>("acme", record));
    EXPECT_EQ(registry.getSelected().getName(), "acme");

    registry.remove("acme");
    EXPECT_FALSE(registry.contains("acme"));
    EXPECT_THROW(static_cast<void>(registry.getSelected()), std::invalid_argument);
    EXPECT_THROW(registry.remove("acme"), std::invalid_argument);

    registry.add(std::make_unique<RecordingBackend>("acme", record));
    EXPECT_EQ(registry.getSelected().getName(), "acme");
}

// The world keeps the same contract with every backend: it checks the values before they reach the backend and reports what the backend found.
TEST_F(BackendRegistry2DTest, GivesTheBackendOfAPluginOnlyCheckedValues) {
    RecordingBackend backend("acme", record);
    PhysicsWorld2D world({.subSteps = 6}, backend);
    EXPECT_EQ(world.getBackendName(), "acme");
    EXPECT_EQ(&world.getBackend(), &backend);
    EXPECT_EQ(record->simulations, 1);
    EXPECT_EQ(record->settings.subSteps, 6);

    EXPECT_THROW(world.setSubSteps(0), std::invalid_argument);
    EXPECT_THROW(world.addBody({.linearDamping = -1.0F}), std::invalid_argument);
    EXPECT_EQ(record->configurations, 0);
    EXPECT_EQ(record->steps, 0);
    EXPECT_EQ(world.getBodyCount(), 0U);

    world.setSubSteps(2);
    world.step(1.0F / 60.0F);
    EXPECT_EQ(record->configurations, 1);
    EXPECT_EQ(record->settings.subSteps, 2);
    EXPECT_EQ(world.computeStateHash(), 1U);

    world.destroy();
    EXPECT_THROW(world.step(1.0F / 60.0F), std::logic_error);
    EXPECT_EQ(record->steps, 1);
}

TEST_F(BackendRegistry2DTest, APluginSwapsTheBackendOf2DPhysicsAndListensToContactsInCpp) {
    test::EngineFixture fixture;
    Physics2DPlugin& physics = fixture.engine().getService<Physics2DPlugin>();
    BackendRegistry2D& backends = physics.getBackends();
    EXPECT_EQ(backends.getSelected().getName(), "box2d");

    backends.add(std::make_unique<RecordingBackend>("acme", record));
    backends.select("acme");
    nodes::NodesPlugin& worlds = fixture.engine().getService<nodes::NodesPlugin>();
    const std::shared_ptr<nodes::World> nodesWorld = worlds.createWorld();
    const std::shared_ptr<PhysicsWorld2D> world = physics.createWorld(*nodesWorld, {.gravity = {}});
    EXPECT_EQ(world->getBackendName(), "acme");
    const std::shared_ptr<nodes::World> otherWorld = worlds.createWorld();
    EXPECT_EQ(physics.createWorld(*otherWorld, {}, backends.get("box2d"))->getBackendName(), "box2d");

    const Body2D crate = world->addBody({.position = {0.0F, 0.0F}});
    const Body2D floor = world->addBody({.type = Body2D::Type::Static, .position = {0.0F, 40.0F}});
    EXPECT_EQ(crate.getPosition().x, 0.0F);
    EXPECT_EQ(world->getBodyCount(), 2U);

    // Without a listener the contact keeps the material of the backend.
    world->step(1.0F / 60.0F);
    EXPECT_FLOAT_EQ(record->friction, 0.6F);
    ASSERT_EQ(world->getContactBegins().size(), 1U);
    EXPECT_EQ(world->getContactBegins()[0].first, crate);
    EXPECT_EQ(world->getContactBegins()[0].second, floor);

    // The listener hears the contact as the handles of the bodies, changes its material and refuses the pair while it wants.
    IceListener ice;
    world->addContactListener(ice);
    world->step(1.0F / 60.0F);
    EXPECT_EQ(ice.validations, 1);
    ASSERT_EQ(ice.adjusted.size(), 1U);
    EXPECT_EQ(ice.adjusted[0].first, crate);
    EXPECT_EQ(ice.adjusted[0].second, floor);
    EXPECT_FLOAT_EQ(ice.adjusted[0].speed, 3.0F);
    EXPECT_FLOAT_EQ(record->friction, 0.0F);

    ice.refused = floor;
    ice.refusing = true;
    world->step(1.0F / 60.0F);
    EXPECT_EQ(ice.validations, 2);
    EXPECT_EQ(ice.adjusted.size(), 1U);
    EXPECT_TRUE(world->getContactBegins().empty());

    world->removeContactListener(ice);
    world->step(1.0F / 60.0F);
    EXPECT_EQ(ice.validations, 2);
    EXPECT_EQ(world->getContactBegins().size(), 1U);
}

} // namespace haylen::physics2d
