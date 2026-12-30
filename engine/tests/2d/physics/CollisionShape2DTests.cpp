#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/physics/box2d/Backend2D.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/PhysicsMaterial2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "support/Physics2DHelper.hpp"

namespace haylen::physics2d {

// Makes shared collision shapes and gives them to bodies, whose compounds give each child its own material, filter and sensor flag and number the children that contacts, sensors and rays report.
class CollisionShape2DTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // The bounds of a body reach the collision margin of the world past its parts on each side, two hundredths of a meter at 64 pixels for each meter.
    static constexpr float kBoundsMargin = 2.0F * 0.02F * 64.0F;

    static void simulate(PhysicsWorld2D& world, int steps) {
        for (int step = 0; step < steps; ++step) {
            world.step(kStep);
        }
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> box(math::Vec2 size) {
        return CollisionShape2D::make(CollisionShape2D::Box{size});
    }

    [[nodiscard]] static std::shared_ptr<const CollisionShape2D> circle(float radius) {
        return CollisionShape2D::make(CollisionShape2D::Circle{radius});
    }

    // Returns the sentence that a shape that cannot be made throws, or nothing when it is made.
    [[nodiscard]] static std::string refusal(CollisionShape2D::Geometry geometry) {
        try {
            static_cast<void>(CollisionShape2D::make(std::move(geometry)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // Returns the child of the compound of `owner` that a contact touches on its side.
    [[nodiscard]] static std::optional<std::uint32_t> childOf(const ContactEvent2D& contact, const Body2D& owner) {
        return contact.first == owner ? contact.firstShape : contact.secondShape;
    }

    std::shared_ptr<box2d::Backend2D> backend = std::make_shared<box2d::Backend2D>();
};

TEST_F(CollisionShape2DTest, RefusesShapesThatCannotCollide) {
    EXPECT_EQ(refusal(CollisionShape2D::Circle{0.0F}), "A physics circle needs a positive, finite radius.");
    EXPECT_EQ(refusal(CollisionShape2D::Circle{-1.0F}), "A physics circle needs a positive, finite radius.");
    EXPECT_EQ(refusal(CollisionShape2D::Box{{0.0F, 10.0F}}), "A physics box needs a positive, finite size.");
    EXPECT_EQ(refusal(CollisionShape2D::Capsule{{}, {1.0F, 0.0F}, 0.0F}), "A physics capsule needs a positive, finite radius.");
    EXPECT_EQ(refusal(CollisionShape2D::Segment{{1.0F, 1.0F}, {1.0F, 1.0F}}), "A physics segment needs two different ends.");
    EXPECT_EQ(refusal(CollisionShape2D::Polygon{{{0.0F, 0.0F}, {1.0F, 0.0F}}}), "A physics polygon needs at least three points.");
    EXPECT_EQ(refusal(CollisionShape2D::Polygon{{{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 0.0F}}}), "A physics polygon needs an outline with an area.");
    EXPECT_EQ(refusal(CollisionShape2D::Chain{{{0.0F, 0.0F}, {1.0F, 0.0F}, {2.0F, 1.0F}}, true}), "A physics chain needs at least four points for a loop and two for an open chain.");
    EXPECT_EQ(refusal(CollisionShape2D::Chain{{{0.0F, 0.0F}}, false}), "A physics chain needs at least four points for a loop and two for an open chain.");
    EXPECT_EQ(refusal(CollisionShape2D::Chain{{{0.0F, 0.0F}, {1.0F, 0.0F}}, false}), "");

    // A compound holds shapes of every other kind, each with valid settings of its own.
    const std::shared_ptr<const CollisionShape2D> nested = CollisionShape2D::make(CollisionShape2D::Compound{{{.shape = box({1.0F, 1.0F})}}});
    const std::shared_ptr<const CollisionShape2D> line = CollisionShape2D::make(CollisionShape2D::Chain{{{0.0F, 0.0F}, {1.0F, 0.0F}}, false});
    EXPECT_EQ(refusal(CollisionShape2D::Compound{{{.shape = nested}}}), "A child of a physics compound cannot be a compound. List its children in the compound instead.");
    EXPECT_EQ(refusal(CollisionShape2D::Compound{{CollisionShape2D::Child{}}}), "Every child of a physics compound needs a shape.");
    EXPECT_EQ(refusal(CollisionShape2D::Compound{{{.shape = line, .sensor = true}}}), "A physics chain cannot be a sensor.");
    EXPECT_THROW(static_cast<void>(CollisionShape2D::make(CollisionShape2D::Compound{{{.shape = box({1.0F, 1.0F}), .material = PhysicsMaterial2D{.density = -1.0F}}}})), std::invalid_argument);
    EXPECT_EQ(nested->getKind(), CollisionShape2D::Kind::Compound);
}

// A concave outline splits into convex pieces of at most eight points, which the body builds as one part each.
TEST_F(CollisionShape2DTest, SplitsConcavePolygonsIntoConvexPieces) {
    const std::vector<math::Vec2> square{{0.0F, 0.0F}, {32.0F, 0.0F}, {32.0F, 32.0F}, {0.0F, 32.0F}};
    const std::shared_ptr<const CollisionShape2D> block = CollisionShape2D::make(CollisionShape2D::Polygon{square});
    ASSERT_EQ(block->getPieces().size(), 1U);
    EXPECT_EQ(block->getPieces()[0], square);
    EXPECT_TRUE(box({1.0F, 1.0F})->getPieces().empty());

    const std::vector<math::Vec2> dent{{0.0F, 0.0F}, {40.0F, 0.0F}, {20.0F, 10.0F}, {40.0F, 40.0F}, {0.0F, 40.0F}};
    const std::shared_ptr<const CollisionShape2D> notch = CollisionShape2D::make(CollisionShape2D::Polygon{dent});
    EXPECT_EQ(notch->getPieces().size(), 2U);

    std::vector<math::Vec2> round;

    for (int corner = 0; corner < 12; ++corner) {
        round.push_back(math::Vec2::fromAngle(static_cast<float>(corner) * 0.5236F, 50.0F));
    }

    const std::shared_ptr<const CollisionShape2D> dial = CollisionShape2D::make(CollisionShape2D::Polygon{round});
    EXPECT_GE(dial->getPieces().size(), 2U);

    for (const std::vector<math::Vec2>& piece : dial->getPieces()) {
        EXPECT_LE(piece.size(), 8U);
    }

    PhysicsWorld2D world{{}, backend};
    const Body2D body = world.addBody({.type = Body2D::Type::Static, .shape = notch});
    EXPECT_EQ(body.getOutlines().size(), notch->getPieces().size());
}

// Children that leave a setting unset take the one of the body, and those that set it keep their own when the body changes.
TEST_F(CollisionShape2DTest, GivesChildrenTheirOwnMaterial) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    const CollisionShape2D::Compound even{{{.shape = box({10.0F, 10.0F}), .position = {-5.0F, 0.0F}}, {.shape = box({10.0F, 10.0F}), .position = {5.0F, 0.0F}}}};
    const CollisionShape2D::Compound weighted{{{.shape = box({10.0F, 10.0F}), .position = {-5.0F, 0.0F}}, {.shape = box({10.0F, 10.0F}), .position = {5.0F, 0.0F}, .material = PhysicsMaterial2D{.density = 3.0F}}}};
    Body2D plain = world.addBody({.shape = CollisionShape2D::make(even)});
    Body2D heavy = world.addBody({.shape = CollisionShape2D::make(weighted), .position = {100.0F, 0.0F}});

    const float mass = plain.getMass();
    EXPECT_NEAR(heavy.getMass(), 2.0F * mass, mass * 1e-3F);
    EXPECT_NEAR(plain.getCenterOfMass().x, 0.0F, 1e-3F);
    EXPECT_NEAR(heavy.getCenterOfMass().x, 2.5F, 1e-3F);

    plain.setMaterial({.density = 2.0F});
    heavy.setMaterial({.density = 2.0F});
    EXPECT_NEAR(plain.getMass(), 2.0F * mass, mass * 1e-3F);
    EXPECT_NEAR(heavy.getMass(), 2.5F * mass, mass * 1e-3F);
    EXPECT_FLOAT_EQ(heavy.getMaterial().density, 2.0F);
}

// One static body holds a floor, a sensor band above it and a shelf whose own filter lets balls of the second category through, and every report names the child it met.
TEST_F(CollisionShape2DTest, GivesChildrenTheirOwnFilterAndSensorFlag) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}}, backend);
    const CollisionShape2D::Compound parts{{
        {.shape = box({400.0F, 20.0F}), .position = {0.0F, 200.0F}},
        {.shape = box({400.0F, 40.0F}), .position = {0.0F, 100.0F}, .sensor = true},
        {.shape = box({100.0F, 10.0F}), .position = {150.0F, 50.0F}, .filter = CollisionFilter2D{.category = 1, .mask = 1}},
    }};
    const Body2D ground = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(parts)});
    const Body2D wide = world.addBody({.shape = circle(8.0F), .position = {-100.0F, 0.0F}});
    const Body2D passing = world.addBody({.shape = circle(8.0F), .filter = {.category = 2}, .position = {130.0F, 0.0F}});
    const Body2D landing = world.addBody({.shape = circle(8.0F), .position = {170.0F, 0.0F}});
    EXPECT_FALSE(ground.isSensor());

    std::map<std::uint64_t, std::optional<std::uint32_t>> touched;
    std::vector<SensorEvent2D> sensed;

    for (int step = 0; step < 120; ++step) {
        world.step(kStep);

        for (const ContactEvent2D& contact : world.getContactBegins()) {
            const Body2D& ball = contact.first == ground ? contact.second : contact.first;
            touched[ball.getId()] = childOf(contact, ground);
        }

        for (const SensorEvent2D& event : world.getSensorBegins()) {
            sensed.push_back(event);
        }
    }

    EXPECT_EQ(touched[wide.getId()], 0U);
    EXPECT_EQ(touched[passing.getId()], 0U);
    EXPECT_EQ(touched[landing.getId()], 2U);
    EXPECT_NEAR(landing.getPosition().y, 37.0F, 1.0F);
    EXPECT_NEAR(passing.getPosition().y, 182.0F, 1.0F);

    ASSERT_EQ(sensed.size(), 2U);

    for (const SensorEvent2D& event : sensed) {
        EXPECT_EQ(event.sensor, ground);
        EXPECT_EQ(event.sensorShape, 1U);
        EXPECT_EQ(event.visitorShape, std::nullopt);
        EXPECT_TRUE(event.visitor == wide || event.visitor == passing);
    }
}

// Removing a child moves every later child down by one index, so the contacts that go on and the rays that come after report the new numbers.
TEST_F(CollisionShape2DTest, RenumbersTheChildrenThatContactsAndHitsReport) {
    PhysicsWorld2D world({.gravity = {0.0F, 980.0F}}, backend);
    Body2D ground = world.addBody({.type = Body2D::Type::Static});

    for (const float x : {-200.0F, 0.0F, 200.0F}) {
        static_cast<void>(ground.addChild({.shape = box({100.0F, 20.0F}), .position = {x, 100.0F}}));
    }

    ASSERT_EQ(ground.getChildCount(), 3U);
    const Body2D ball = world.addBody({.shape = circle(8.0F), .position = {200.0F, 0.0F}});
    simulate(world, 90);
    ASSERT_EQ(ball.getContacts().size(), 1U);
    EXPECT_EQ(ball.getContacts()[0].firstShape, std::nullopt);
    EXPECT_EQ(ball.getContacts()[0].secondShape, 2U);
    EXPECT_EQ(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({0.0F, 0.0F}, {0.0F, 200.0F}))).shape, 1U);

    ground.removeChild(0);
    EXPECT_EQ(ground.getChildCount(), 2U);
    ASSERT_EQ(ball.getContacts().size(), 1U);
    EXPECT_EQ(ball.getContacts()[0].secondShape, 1U);
    EXPECT_EQ(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({0.0F, 0.0F}, {0.0F, 200.0F}))).shape, 0U);
    EXPECT_FALSE(world.raycast(math::Ray2D::between({-200.0F, 0.0F}, {-200.0F, 200.0F})).has_value());

    simulate(world, 10);
    ASSERT_EQ(ball.getContacts().size(), 1U);
    EXPECT_EQ(ball.getContacts()[0].secondShape, 1U);
    EXPECT_NEAR(ball.getPosition().y, 82.0F, 1.0F);

    // A new child takes the next index, and an index past the last child is refused.
    EXPECT_EQ(ground.addChild({.shape = box({100.0F, 20.0F}), .position = {-200.0F, 100.0F}}), 2U);
    EXPECT_EQ(test::Physics2DHelper::requireHit(world.raycast(math::Ray2D::between({-200.0F, 0.0F}, {-200.0F, 200.0F}))).shape, 2U);
    EXPECT_THROW(ground.removeChild(3), std::out_of_range);
}

// A new shape replaces every part, with the mass and bounds of the new one, and only a compound or no shape takes children.
TEST_F(CollisionShape2DTest, ReplacesEveryPartWithANewShape) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    Body2D body = world.addBody({.shape = box({20.0F, 20.0F})});
    const float mass = body.getMass();
    EXPECT_NEAR(body.getBounds().width, 20.0F + kBoundsMargin, 0.01F);
    EXPECT_THROW(static_cast<void>(body.addChild({.shape = circle(4.0F)})), std::logic_error);
    EXPECT_THROW(static_cast<void>(body.getChildCount()), std::logic_error);

    body.setShape(box({40.0F, 20.0F}));
    EXPECT_NEAR(body.getMass(), 2.0F * mass, mass * 1e-3F);
    EXPECT_NEAR(body.getBounds().width, 40.0F + kBoundsMargin, 0.01F);
    EXPECT_EQ(body.getOutlines().size(), 1U);

    const std::shared_ptr<const CollisionShape2D> pair = CollisionShape2D::make(CollisionShape2D::Compound{{{.shape = box({20.0F, 20.0F}), .position = {-50.0F, 0.0F}}, {.shape = box({20.0F, 20.0F}), .position = {50.0F, 0.0F}}}});
    body.setShape(pair);
    EXPECT_EQ(body.getShape(), pair);
    EXPECT_EQ(body.getChildCount(), 2U);
    EXPECT_NEAR(body.getMass(), 2.0F * mass, mass * 1e-3F);
    EXPECT_NEAR(body.getBounds().width, 120.0F + kBoundsMargin, 0.01F);
    EXPECT_EQ(body.getOutlines().size(), 2U);

    body.setShape(nullptr);
    EXPECT_EQ(body.getShape(), nullptr);
    EXPECT_TRUE(body.getOutlines().empty());
    EXPECT_EQ(body.getChildCount(), 0U);

    // A sensor body cannot take a chain, and keeps the shape it had.
    body.setShape(box({20.0F, 20.0F}));
    body.setSensor(true);
    EXPECT_TRUE(body.isSensor());
    EXPECT_THROW(body.setShape(CollisionShape2D::make(CollisionShape2D::Chain{{{0.0F, 0.0F}, {10.0F, 0.0F}}, false})), std::invalid_argument);
    EXPECT_EQ(body.getShape()->getKind(), CollisionShape2D::Kind::Box);
}

// Queries, picks and the overlaps of sensors report a body once, however many of its parts they find.
TEST_F(CollisionShape2DTest, ReportsEachBodyOnce) {
    PhysicsWorld2D world({.gravity = {}}, backend);
    const CollisionShape2D::Compound crossed{{{.shape = box({60.0F, 10.0F})}, {.shape = box({10.0F, 60.0F})}, {.shape = circle(8.0F), .position = {20.0F, 0.0F}}}};
    const Body2D cross = world.addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(crossed), .sensor = true});
    const Body2D coin = world.addBody({.shape = circle(3.0F), .position = {50.0F, 0.0F}});

    const PhysicsQueryFilter2D sensors{.sensors = true};
    std::vector<Body2D> bodies;
    world.queryRect({-25.0F, -25.0F, 50.0F, 50.0F}, bodies, sensors);
    EXPECT_EQ(bodies, std::vector<Body2D>{cross});
    world.queryCircle({.center = {0.0F, 0.0F}, .radius = 20.0F}, bodies, sensors);
    EXPECT_EQ(bodies, std::vector<Body2D>{cross});
    world.queryPoint({2.0F, 2.0F}, bodies, sensors);
    EXPECT_EQ(bodies, std::vector<Body2D>{cross});
    world.pick({20.0F, 0.0F}, 30.0F, bodies, sensors);
    EXPECT_EQ(bodies, (std::vector<Body2D>{cross, coin}));
    world.pick({50.0F, 0.0F}, 30.0F, bodies, sensors);
    EXPECT_EQ(bodies, (std::vector<Body2D>{coin, cross}));

    const Body2D visitor = world.addBody({.shape = circle(2.0F), .position = {18.0F, 0.0F}});
    world.step(kStep);
    EXPECT_EQ(cross.getOverlaps(), std::vector<Body2D>{visitor});
}

} // namespace haylen::physics2d
