#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/ContactRules2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"

namespace haylen::physics2d {

// A crate flung at the floor at 10 meters per second, in a world without gravity, so its impact is the only thing that stops it.
class Contact2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;
    static constexpr float kSpeed = 640.0F;

    Contact2DTest() {
        static_cast<void>(world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{400.0F, 20.0F}}), .position = {0.0F, 200.0F}}));
    }

    // Steps until a contact begins, and returns the step it began in.
    std::vector<ContactEvent2D> stepUntilContact() {
        for (int step = 0; step < 120; ++step) {
            world.step(kStep);

            if (!world.getContactBegins().empty()) {
                return world.getContactBegins();
            }
        }

        return {};
    }

    // Refuses every pair of one body and makes every contact bounce fully.
    class BouncyListener final : public ContactListener2D {
      public:
        [[nodiscard]] bool validate(const Body2D& first, const Body2D& second) override {
            return first != refused && second != refused;
        }

        void adjust(const ContactEvent2D& contact, Settings& settings) override {
            settings.restitution = 1.0F;
            adjusted = contact.pointCount > 0 && contact.speed > 0.0F;
        }

        Body2D refused;
        bool adjusted = false;
    };

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world{{.gravity = {}, .pixelsPerMeter = 64.0F}, backend};
    Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{32.0F, 32.0F}}), .position = {0.0F, 0.0F}, .linearVelocity = {0.0F, kSpeed}});
};

// A contact that begins reports the impact the step solved: how fast its points closed in before the solve, the normal, the impulse of each point that stopped the crate and where the points are.
TEST_F(Contact2DTest, ReportsTheImpactOfAContactThatBegins) {
    const std::vector<ContactEvent2D> begins = stepUntilContact();
    ASSERT_EQ(begins.size(), 1U);
    const ContactEvent2D& impact = begins[0];
    ASSERT_EQ(impact.pointCount, 2U);
    EXPECT_NEAR(impact.speed, kSpeed, kSpeed * 0.05F);
    EXPECT_NEAR(std::fabs(impact.normal.y), 1.0F, 1e-4F);
    EXPECT_GT(impact.points[0].normalImpulse + impact.points[1].normalImpulse, 0.0F);
    EXPECT_NEAR(impact.points[0].point.y, 190.0F, 2.0F);
    EXPECT_LT(impact.points[0].separation, 1.0F);
    EXPECT_EQ(impact.getPoints().size(), 2U);
}

// A hit reports the approach speed and the points of the contact it hit with.
TEST_F(Contact2DTest, ReportsTheContactOfAHit) {
    std::vector<ContactEvent2D> hits;
    for (int step = 0; step < 120 && hits.empty(); ++step) {
        world.step(kStep);
        hits = world.getContactHits();
    }

    ASSERT_EQ(hits.size(), 1U);
    EXPECT_NEAR(hits[0].speed, kSpeed, kSpeed * 0.05F);
    EXPECT_EQ(hits[0].pointCount, 2U);
}

// A listener changes the material of a contact before the solver takes it, with the points and the approach speed of the contact, so a crate that would stop bounces back at its speed.
TEST_F(Contact2DTest, LetsAContactListenerChangeTheMaterialOfAContact) {
    BouncyListener listener;
    world.addContactListener(listener);
    world.addContactListener(listener);

    ASSERT_EQ(stepUntilContact().size(), 1U);
    world.step(kStep);
    EXPECT_TRUE(listener.adjusted);
    EXPECT_LT(crate.getLinearVelocity().y, -kSpeed * 0.8F);
}

// A listener that refuses a pair lets its bodies pass through each other, and a crate already at rest falls through the floor once a listener that refuses it joins the world, until the listener leaves.
TEST_F(Contact2DTest, RefusesThePairsOfABodyAtRestOnceTheListenerJoins) {
    PhysicsWorld2D resting({.gravity = {0.0F, 980.0F}, .pixelsPerMeter = 64.0F}, backend);
    static_cast<void>(resting.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{400.0F, 20.0F}}), .position = {0.0F, 100.0F}}));
    Body2D box = resting.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{40.0F, 40.0F}}), .position = {0.0F, 70.0F}, .sleepEnabled = false});
    for (int step = 0; step < 60; ++step) {
        resting.step(kStep);
    }

    ASSERT_NEAR(box.getPosition().y, 70.0F, 1.0F);
    BouncyListener listener;
    listener.refused = box;
    resting.addContactListener(listener);
    for (int step = 0; step < 30; ++step) {
        resting.step(kStep);
    }

    EXPECT_GT(box.getPosition().y, 140.0F);
    resting.removeContactListener(listener);
    resting.removeContactListener(listener);
    box.setPosition({0.0F, 70.0F});
    box.setLinearVelocity({});
    for (int step = 0; step < 60; ++step) {
        resting.step(kStep);
    }

    EXPECT_NEAR(box.getPosition().y, 70.0F, 1.0F);
}

// A crate at rest on the floor pushes it with its weight, so the impulses of its contact over a sub-step stand for its mass times the gravity, and it closes in on nothing.
TEST(ContactRest2DTest, ReportsTheWeightOfABodyAtRest) {
    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}, .pixelsPerMeter = 64.0F}, backend);
    const Body2D floor = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{400.0F, 20.0F}}), .position = {0.0F, 100.0F}});
    const Body2D crate = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{40.0F, 40.0F}}), .position = {0.0F, 70.0F}});

    constexpr float kStep = 1.0F / 60.0F;
    for (int step = 0; step < 120; ++step) {
        world.step(kStep);
    }

    const std::vector<ContactEvent2D> contacts = crate.getContacts();
    ASSERT_EQ(contacts.size(), 1U);
    const ContactEvent2D& resting = contacts[0];
    EXPECT_EQ(resting.first, crate);
    EXPECT_EQ(resting.second, floor);
    EXPECT_EQ(resting.pointCount, 2U);

    const float subStep = kStep / static_cast<float>(world.getSubSteps());
    const float force = (resting.points[0].normalImpulse + resting.points[1].normalImpulse) / subStep;
    EXPECT_NEAR(force, crate.getMass() * 980.0F, crate.getMass() * 980.0F * 0.02F);
    EXPECT_LT(resting.speed, 20.0F);
    EXPECT_NEAR(resting.normal.y, 1.0F, 1e-4F);
    EXPECT_NEAR(resting.points[0].point.y, 90.0F, 1.0F);
}

// The rules keep a ghost out of the floor by their categories and make a crate of another category bounce back at its speed, while a set of rules with a mistake leaves the rules that the world had.
TEST_F(Contact2DTest, KeepsApartThePairsThatTheRulesIgnoreAndGivesTheMaterialsThatTheyName) {
    constexpr std::uint32_t kGhost = 2;
    constexpr std::uint32_t kBouncy = 4;
    crate.setFilter({.category = kBouncy});
    const Body2D ghost = world.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{32.0F, 32.0F}}), .filter = {.category = kGhost}, .position = {100.0F, 0.0F}, .linearVelocity = {0.0F, kSpeed}});
    world.setContactRules({.ignoredCategories = {{.first = kGhost, .second = 1}}, .materials = {{.first = kBouncy, .restitution = 1.0F}}});

    EXPECT_THROW(world.setContactRules({.materials = {{.first = kBouncy}}}), std::invalid_argument);
    EXPECT_THROW(world.setContactRules({.ignoredGroups = {{.first = 3}}}), std::invalid_argument);
    ASSERT_EQ(world.getContactRules().materials.size(), 1U);

    for (int step = 0; step < 60; ++step) {
        world.step(kStep);
    }

    EXPECT_LT(crate.getLinearVelocity().y, -kSpeed * 0.8F);
    EXPECT_GT(ghost.getPosition().y, 260.0F);
}

// A body that a plate carries keeps telling its contact until it falls asleep, and starts again once it wakes, without a new begin.
TEST_F(Contact2DTest, TellsAContactThatContinuesAndTheSleepOfItsBody) {
    PhysicsWorld2D falling{{.pixelsPerMeter = 64.0F}, backend};
    const Body2D plate = falling.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{{400.0F, 20.0F}}), .events = {.persist = true}, .position = {0.0F, 60.0F}});
    Body2D weight = falling.addBody({.shape = CollisionShape2D::make(CollisionShape2D::Box{{32.0F, 32.0F}}), .events = {.persist = true, .sleep = true}});

    falling.step(kStep);
    ASSERT_EQ(falling.getWokenBodies(), std::vector<Body2D>{weight});

    PhysicsWorld2D::State fallingState;
    falling.save(fallingState);
    int begins = 0;
    int asleepAfter = 0;
    for (int step = 0; step < 300 && asleepAfter == 0; ++step) {
        falling.step(kStep);
        const bool began = std::ranges::any_of(falling.getContactBegins(), [weight](const ContactEvent2D& contact) { return contact.first == weight || contact.second == weight; });
        const auto continued = std::ranges::count_if(falling.getContactPersists(), [weight](const ContactEvent2D& contact) { return contact.first == weight || contact.second == weight; });
        const bool slept = !falling.getSleepingBodies().empty();
        begins += began ? 1 : 0;
        asleepAfter = slept ? step : 0;
        ASSERT_EQ(continued, begins == 1 && !began && !slept ? 1 : 0) << step;
    }

    ASSERT_GT(asleepAfter, 0);
    ASSERT_EQ(falling.getSleepingBodies(), std::vector<Body2D>{weight});
    falling.step(kStep);
    EXPECT_TRUE(falling.getSleepingBodies().empty());

    weight.setAwake(true);
    falling.step(kStep);
    EXPECT_EQ(falling.getWokenBodies(), std::vector<Body2D>{weight});
    EXPECT_TRUE(falling.getContactBegins().empty());
    ASSERT_EQ(falling.getContactPersists().size(), 1U);
    EXPECT_GT(falling.getContactPersists()[0].points[0].normalImpulse, 0.0F);
    EXPECT_TRUE(falling.getContactPersists()[0].first == plate || falling.getContactPersists()[0].second == plate);

    // A state from before the sleep tells it again, in the same step.
    falling.restore(fallingState);
    EXPECT_TRUE(falling.getSleepingBodies().empty());
    for (int step = 0; step <= asleepAfter; ++step) {
        falling.step(kStep);
        ASSERT_EQ(falling.getSleepingBodies().empty(), step != asleepAfter) << step;
        ASSERT_TRUE(falling.getWokenBodies().empty());
    }
}

} // namespace haylen::physics2d
