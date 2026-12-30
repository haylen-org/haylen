#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/physics/jolt/Backend3D.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/ContactRules3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/math/Math.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::physics3d {

class PhysicsContact3DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // Counts the events of every step of a world by kind.
    struct Counts {
        std::size_t begins = 0;
        std::size_t persists = 0;
        std::size_t ends = 0;
        std::size_t hits = 0;
        std::size_t sensorBegins = 0;
        std::size_t sensorEnds = 0;
        std::size_t wakes = 0;
        std::size_t sleeps = 0;

        void add(const PhysicsWorld3D& world) {
            begins += world.getContactBegins().size();
            persists += world.getContactPersists().size();
            ends += world.getContactEnds().size();
            hits += world.getContactHits().size();
            sensorBegins += world.getSensorBegins().size();
            sensorEnds += world.getSensorEnds().size();
            wakes += world.getWokenBodies().size();
            sleeps += world.getSleepingBodies().size();
        }
    };

    // Lets every pair touch, makes every contact bounce fully and refuses the pairs of one body.
    class BouncyListener final : public ContactListener3D {
      public:
        [[nodiscard]] bool validate(const Body3D& first, const Body3D& second) override {
            return first != refused && second != refused;
        }
        void adjust(const ContactEvent3D&, Settings& settings) override {
            settings.restitution = 1.0F;
        }

        Body3D refused;
    };

    [[nodiscard]] std::shared_ptr<const CollisionShape3D> make(CollisionShape3D::Geometry geometry) const {
        return backend->createShape({.geometry = std::move(geometry)});
    }

    // A floor whose top lies at zero, a hundred meters wide.
    Body3D addFloor(PhysicsWorld3D& world, Body3D::Events events = {}) const {
        return world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {100.0F, 1.0F, 100.0F}}), .position = {0.0F, -0.5F, 0.0F}, .events = events});
    }

    static Counts run(PhysicsWorld3D& world, int steps) {
        Counts counts;
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
            counts.add(world);
        }

        return counts;
    }

    std::shared_ptr<jolt::Backend3D> backend = std::make_shared<jolt::Backend3D>();
    std::shared_ptr<const CollisionShape3D> ball = make(CollisionShape3D::Sphere{.radius = 0.5F});
};

TEST_F(PhysicsContact3DTest, BeginsAContactOnceWithItsNormalPointsAndTheImpulseOfTheSolver) {
    PhysicsWorld3D world({}, backend);
    const Body3D floor = addFloor(world);
    const Body3D dropped = world.addBody({.shape = ball, .position = {0.0F, 2.0F, 0.0F}});

    bool begun = false;
    for (int step = 0; step < 120 && !begun; ++step) {
        world.step(kStep);
        begun = !world.getContactBegins().empty();
    }

    ASSERT_TRUE(begun);
    const ContactEvent3D& contact = world.getContactBegins().front();
    const bool ballFirst = contact.first == dropped;
    EXPECT_EQ(ballFirst ? contact.second : contact.first, floor);
    EXPECT_NEAR(contact.normal.y, ballFirst ? -1.0F : 1.0F, 1.0e-3F);
    ASSERT_EQ(contact.pointCount, 1U);
    EXPECT_NEAR(contact.points[0].point.y, 0.0F, 0.05F);
    EXPECT_GT(contact.speed, 4.0F);
    EXPECT_GT(contact.points[0].normalImpulse, dropped.getMass() * 4.0F);

    const Counts later = run(world, 60);
    EXPECT_EQ(later.begins, 0U);
    EXPECT_EQ(later.ends, 0U);
}

// A ball at rest presses on the floor with its weight, so the solver applies its weight over one step at the point it rests on.
TEST_F(PhysicsContact3DTest, ReportsTheWeightOfABodyAtRestInTheImpulseOfAPersistingContact) {
    PhysicsWorld3D world({.sleepEnabled = false}, backend);
    addFloor(world);
    const Body3D resting = world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}, .events = {.persist = true}});
    static_cast<void>(run(world, 60));

    world.step(kStep);
    ASSERT_EQ(world.getContactPersists().size(), 1U);
    const ContactEvent3D& contact = world.getContactPersists().front();
    ASSERT_EQ(contact.pointCount, 1U);
    EXPECT_NEAR(contact.points[0].normalImpulse, resting.getMass() * math::Math::kStandardGravity * kStep, resting.getMass() * math::Math::kStandardGravity * kStep * 0.05F);
    EXPECT_NEAR(contact.speed, 0.0F, 0.05F);
}

// A crate that friction holds on a slope presses into the slope with the part of its weight across the slope, and the friction of the contact holds against the part along it, while its points lie where the bodies overlap.
TEST_F(PhysicsContact3DTest, ReportsTheFrictionThatHoldsACrateOnASlopeInTheTangentImpulse) {
    PhysicsWorld3D world({.sleepEnabled = false}, backend);
    const float angle = 0.35F;
    const math::Quat tilt = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, angle);
    world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {20.0F, 1.0F, 20.0F}}), .rotation = tilt, .friction = 1.0F});
    const math::Vec3 above = tilt.rotate({0.0F, 1.0F, 0.0F});
    const Body3D crate = world.addBody({.shape = make(CollisionShape3D::Box{.size = {1.0F, 1.0F, 1.0F}}), .position = above, .rotation = tilt, .friction = 1.0F, .events = {.persist = true}});
    static_cast<void>(run(world, 120));

    world.step(kStep);
    ASSERT_EQ(world.getContactPersists().size(), 1U);
    const ContactEvent3D& contact = world.getContactPersists().front();
    ASSERT_GT(contact.pointCount, 0U);
    float normalImpulse = 0.0F;
    for (const ContactPoint3D& point : contact.getPoints()) {
        normalImpulse += point.normalImpulse;
        EXPECT_LE(point.separation, 0.01F);
    }

    const float weight = crate.getMass() * math::Math::kStandardGravity * kStep;
    EXPECT_NEAR(normalImpulse, weight * std::cos(angle), weight * 0.05F);
    EXPECT_NEAR(contact.tangentImpulse, weight * std::sin(angle), weight * 0.05F);
}

TEST_F(PhysicsContact3DTest, EndsAContactOnceWhenTheBodiesPartAndWhenABodyGoes) {
    PhysicsWorld3D world({.sleepEnabled = false}, backend);
    addFloor(world);
    Body3D dropped = world.addBody({.shape = ball, .position = {0.0F, 0.6F, 0.0F}});
    const Counts landing = run(world, 30);
    EXPECT_EQ(landing.begins, 1U);

    dropped.setPosition({0.0F, 5.0F, 0.0F});
    const Counts lifted = run(world, 2);
    EXPECT_EQ(lifted.ends, 1U);

    const Counts again = run(world, 90);
    EXPECT_EQ(again.begins, 1U);
    dropped.remove();
    world.step(kStep);
    ASSERT_EQ(world.getContactEnds().size(), 1U);
    EXPECT_FALSE(world.getContactEnds().front().first.isValid() && world.getContactEnds().front().second.isValid());
}

// A body that falls asleep keeps its contacts without events, and a wake that finds the bodies still touching continues the contact without a new begin.
TEST_F(PhysicsContact3DTest, KeepsTheContactsOfABodyThatSleepsAndContinuesThemWhenItWakes) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D resting = world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}, .events = {.persist = true}});
    const Counts settled = run(world, 150);
    ASSERT_FALSE(resting.isAwake());
    EXPECT_EQ(settled.begins, 1U);
    EXPECT_EQ(settled.ends, 0U);

    const Counts asleep = run(world, 30);
    EXPECT_EQ(asleep.begins + asleep.ends + asleep.persists, 0U);

    resting.setAwake(true);
    const Counts awake = run(world, 5);
    EXPECT_EQ(awake.begins, 0U);
    EXPECT_EQ(awake.ends, 0U);
    EXPECT_GE(awake.persists, 4U);
}

// A sleeping body that a falling ball strikes reads at rest, so the closing speed is the speed of the falling ball alone, and its contact with the floor goes on.
TEST_F(PhysicsContact3DTest, MeasuresTheSpeedOfAContactWithTheVelocitiesAsTheStepBegan) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Body3D resting = world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}});
    static_cast<void>(run(world, 150));
    ASSERT_FALSE(resting.isAwake());

    const Body3D falling = world.addBody({.shape = ball, .position = {0.0F, 3.0F, 0.0F}});
    bool struck = false;
    std::size_t ends = 0;
    for (int step = 0; step < 120 && !struck; ++step) {
        const float speed = falling.getLinearVelocity().y;
        world.step(kStep);
        ends += world.getContactEnds().size();
        for (const ContactEvent3D& contact : world.getContactBegins()) {
            const bool pair = (contact.first == falling && contact.second == resting) || (contact.first == resting && contact.second == falling);
            ASSERT_TRUE(pair);
            EXPECT_NEAR(contact.speed, -speed, 1.0e-3F);
            struck = true;
        }
    }

    EXPECT_TRUE(struck);
    EXPECT_EQ(ends, 0U);
}

// Each collision step measures its contacts with the velocities that it began with, so a body at rest reads about 0 with several collision steps too.
TEST_F(PhysicsContact3DTest, MeasuresABodyAtRestAsStillInEveryCollisionStep) {
    PhysicsWorld3D world({.collisionSteps = 2, .sleepEnabled = false}, backend);
    addFloor(world);
    static_cast<void>(world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}, .events = {.persist = true}}));
    static_cast<void>(run(world, 60));

    world.step(kStep);
    ASSERT_EQ(world.getContactPersists().size(), 1U);
    EXPECT_NEAR(world.getContactPersists().front().speed, 0.0F, 0.01F);
}

// The ball starts out of reach of the floor in the first collision step and strikes it in the second, so the two never part for a whole step.
TEST_F(PhysicsContact3DTest, GoesOnWithAContactThatPartsAndMeetsAgainWithinOneStep) {
    PhysicsWorld3D world({.collisionSteps = 2, .sleepEnabled = false}, backend);
    addFloor(world);
    Body3D bouncing = world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}});
    ASSERT_EQ(run(world, 60).begins, 1U);

    bouncing.setPosition({0.0F, 0.53F, 0.0F});
    bouncing.setLinearVelocity({0.0F, -5.0F, 0.0F});
    const Counts counts = run(world, 1);
    EXPECT_EQ(counts.begins, 0U);
    EXPECT_EQ(counts.ends, 0U);
}

TEST_F(PhysicsContact3DTest, EndsTheContactsOfASleepingBodyThatGoesOrIsTurnedOff) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D first = world.addBody({.shape = ball, .position = {-2.0F, 0.5F, 0.0F}});
    Body3D second = world.addBody({.shape = ball, .position = {2.0F, 0.5F, 0.0F}});
    static_cast<void>(run(world, 150));
    ASSERT_FALSE(first.isAwake() || second.isAwake());

    first.remove();
    const Counts gone = run(world, 2);
    EXPECT_EQ(gone.ends, 1U);

    second.setEnabled(false);
    const Counts off = run(world, 2);
    EXPECT_EQ(off.ends, 1U);
    EXPECT_EQ(off.begins, 0U);
}

// A sleeping body that wakes away from what it rested on ends that contact once, after its first step awake.
TEST_F(PhysicsContact3DTest, EndsTheContactOfASleepingBodyThatWakesApartAfterItsFirstStepAwake) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D resting = world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}});
    static_cast<void>(run(world, 150));
    ASSERT_FALSE(resting.isAwake());

    resting.setPosition({0.0F, 6.0F, 0.0F});
    resting.setAwake(true);
    world.step(kStep);
    ASSERT_EQ(world.getContactEnds().size(), 1U);
    EXPECT_EQ(run(world, 10).ends, 0U);
}

// A sensor that a ball falls through reports the ball entering once and leaving once, however many steps it spends inside.
TEST_F(PhysicsContact3DTest, ReportsABodyEnteringAndLeavingASensorExactlyOnce) {
    PhysicsWorld3D world({}, backend);
    const Body3D zone = world.addBody({.type = Body3D::Type::Static, .shape = make(CollisionShape3D::Box{.size = {4.0F, 2.0F, 4.0F}}), .position = {0.0F, 5.0F, 0.0F}, .sensor = true});
    const Body3D dropped = world.addBody({.shape = ball, .position = {0.0F, 8.0F, 0.0F}});

    std::size_t begins = 0;
    std::size_t ends = 0;
    for (int step = 0; step < 90; ++step) {
        world.step(kStep);
        for (const SensorEvent3D& event : world.getSensorBegins()) {
            EXPECT_EQ(event.sensor, zone);
            EXPECT_EQ(event.visitor, dropped);
            ++begins;
        }

        ends += world.getSensorEnds().size();
    }

    EXPECT_LT(dropped.getPosition().y, 3.0F);
    EXPECT_EQ(begins, 1U);
    EXPECT_EQ(ends, 1U);
    EXPECT_TRUE(world.getContactBegins().empty());
}

TEST_F(PhysicsContact3DTest, RaisesOnlyTheEventsThatTheSwitchesOfTheBodiesAskFor) {
    PhysicsWorld3D world({.sleepEnabled = false, .hitThreshold = 3.0F}, backend);
    addFloor(world, {.contact = false, .sensor = false});
    const Body3D quiet = world.addBody({.shape = ball, .position = {-3.0F, 0.6F, 0.0F}, .events = {.contact = false}});
    const Body3D fast = world.addBody({.shape = ball, .position = {3.0F, 4.0F, 0.0F}, .events = {.contact = false, .persist = true, .hit = true}});
    const Body3D slow = world.addBody({.shape = ball, .position = {0.0F, 0.55F, 0.0F}, .events = {.contact = false, .hit = true}});

    const Counts counts = run(world, 120);
    EXPECT_EQ(counts.begins, 0U);
    EXPECT_EQ(counts.hits, 1U);
    EXPECT_GT(counts.persists, 50U);
    EXPECT_LE(counts.persists, 120U);
    EXPECT_TRUE(quiet.isValid() && slow.isValid() && fast.isValid());
    EXPECT_EQ(fast.getEvents(), (Body3D::Events{.contact = false, .persist = true, .hit = true}));
}

TEST_F(PhysicsContact3DTest, ReportsTheBodiesThatFallAsleepAndWakeWhenTheyAskForIt) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    Body3D dropped = world.addBody({.shape = ball, .position = {0.0F, 0.5F, 0.0F}, .events = {.sleep = true}});
    const Counts settled = run(world, 120);
    EXPECT_EQ(settled.sleeps, 1U);
    EXPECT_FALSE(dropped.isAwake());

    dropped.setAwake(true);
    world.step(kStep);
    ASSERT_EQ(world.getWokenBodies().size(), 1U);
    EXPECT_EQ(world.getWokenBodies().front(), dropped);
}

TEST_F(PhysicsContact3DTest, LetsAContactListenerRefusePairsAndChangeTheirMaterial) {
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    BouncyListener listener;
    const Body3D ghost = world.addBody({.shape = ball, .position = {-2.0F, 2.0F, 0.0F}});
    const Body3D bouncer = world.addBody({.shape = ball, .position = {2.0F, 2.0F, 0.0F}, .linearDamping = 0.0F});
    listener.refused = ghost;
    world.addContactListener(listener);
    world.addContactListener(listener);

    float highest = 0.0F;
    bool landed = false;
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
        landed = landed || !world.getContactBegins().empty();
        if (landed) {
            highest = std::max(highest, bouncer.getPosition().y);
        }
    }

    EXPECT_LT(ghost.getPosition().y, -2.0F);
    EXPECT_GT(highest, 1.5F);
    world.removeContactListener(listener);
    world.removeContactListener(listener);
}

// The rules keep a ghost out of the floor by their categories and make a ball of another category bounce, while a set of rules with a mistake leaves the rules that the world had.
TEST_F(PhysicsContact3DTest, KeepsApartThePairsThatTheRulesIgnoreAndGivesTheMaterialsThatTheyName) {
    constexpr std::uint32_t kGhost = 2;
    constexpr std::uint32_t kBouncy = 4;
    PhysicsWorld3D world({}, backend);
    addFloor(world);
    const Body3D ghost = world.addBody({.shape = ball, .position = {-2.0F, 2.0F, 0.0F}, .filter = {.category = kGhost}});
    const Body3D bouncer = world.addBody({.shape = ball, .position = {2.0F, 2.0F, 0.0F}, .linearDamping = 0.0F, .filter = {.category = kBouncy}});
    world.setContactRules({.ignoredCategories = {{.first = 1, .second = kGhost}}, .materials = {{.first = kBouncy, .restitution = 1.0F}}});

    EXPECT_THROW(world.setContactRules({.materials = {{.first = kBouncy, .friction = -1.0F}}}), std::invalid_argument);
    ASSERT_EQ(world.getContactRules().ignoredCategories.size(), 1U);

    float highest = 0.0F;
    bool landed = false;
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
        landed = landed || !world.getContactBegins().empty();
        if (landed) {
            highest = std::max(highest, bouncer.getPosition().y);
        }
    }

    EXPECT_LT(ghost.getPosition().y, -2.0F);
    EXPECT_GT(highest, 1.5F);
}

// Many threads record the events of a big step at once, and the world hands them out in the order of their bodies, so two runs that step alike report alike.
TEST_F(PhysicsContact3DTest, ReportsTheSameEventsInTheSameOrderWhateverThreadsRecordThem) {
    core::JobSystem jobs{[](const std::string& error) { FAIL() << error; }};
    std::vector<std::vector<std::uint64_t>> orders;
    for (int run = 0; run < 2; ++run) {
        PhysicsWorld3D world({.threads = 4}, backend, &jobs);
        addFloor(world);
        const std::shared_ptr<const CollisionShape3D> pebble = make(CollisionShape3D::Sphere{.radius = 0.2F});
        for (int index = 0; index < 1100; ++index) {
            world.addBody({.shape = pebble, .position = {static_cast<float>(index % 33) * 0.6F - 10.0F, 0.3F + static_cast<float>(index / 33) * 0.5F, 0.0F}});
        }

        std::vector<std::uint64_t> order;
        for (int step = 0; step < 40; ++step) {
            world.step(kStep);
            for (const ContactEvent3D& contact : world.getContactBegins()) {
                order.push_back(contact.first.getId());
                order.push_back(contact.second.getId());
            }
        }

        EXPECT_EQ(world.getStats().stepThreads, 4);
        orders.push_back(std::move(order));
    }

    EXPECT_FALSE(orders[0].empty());
    EXPECT_EQ(orders[0], orders[1]);
}

// The lists of events grow to the most events of a step, after which steps with events allocate nothing.
TEST_F(PhysicsContact3DTest, StepsWithContactEventsWithoutAllocating) {
    PhysicsWorld3D world({.sleepEnabled = false}, backend);
    addFloor(world, {.persist = true});
    for (int index = 0; index < 20; ++index) {
        world.addBody({.shape = ball, .position = {static_cast<float>(index) * 1.2F - 12.0F, 0.5F, 0.0F}, .events = {.persist = true, .hit = true}});
    }

    static_cast<void>(run(world, 30));
    const test::AllocationTracker tracker;
    const Counts counts = run(world, 30);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(counts.persists, 20U * 30U);
}

} // namespace haylen::physics3d
