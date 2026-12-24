#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "haylen/2d/animation/Chain2D.hpp"

namespace haylen::animation2d {

class Chain2DTest : public ::testing::Test {
  protected:
    // Expects every segment to keep its length.
    static void expectLengths(const Chain2D& chain) {
        for (std::size_t index = 0; index < chain.getLengths().size(); ++index) {
            EXPECT_NEAR(math::Vec2::distance(chain.getPoints()[index], chain.getPoints()[index + 1]), chain.getLengths()[index], 1e-3F) << "Segment " << index;
        }
    }

    // Returns the largest bend between two segments in a row.
    static float largestBend(const Chain2D& chain) {
        float largest = 0.0F;
        for (std::size_t index = 2; index < chain.size(); ++index) {
            const math::Vec2 previous = chain.getPoints()[index - 1] - chain.getPoints()[index - 2];
            const math::Vec2 next = chain.getPoints()[index] - chain.getPoints()[index - 1];
            largest = std::max(largest, std::abs(std::atan2(math::Vec2::cross(previous, next), math::Vec2::dot(previous, next))));
        }

        return largest;
    }
};

TEST_F(Chain2DTest, ReachesATargetInReachAndKeepsItsRootAndLengths) {
    Chain2D arm({.root = {10.0F, 20.0F}, .lengths = {50.0F, 40.0F, 30.0F}});
    EXPECT_FLOAT_EQ(arm.getTotalLength(), 120.0F);
    EXPECT_NEAR(arm.getEnd().x, 130.0F, 1e-3F);

    EXPECT_TRUE(arm.reach({70.0F, 90.0F}, {.tolerance = 0.01F}));
    EXPECT_NEAR(math::Vec2::distance(arm.getEnd(), {70.0F, 90.0F}), 0.0F, 0.01F);
    EXPECT_EQ(arm.getRoot(), (math::Vec2{10.0F, 20.0F}));
    expectLengths(arm);
}

TEST_F(Chain2DTest, StretchesStraightTowardATargetOutOfReach) {
    Chain2D arm({.lengths = {30.0F, 30.0F}});
    EXPECT_FALSE(arm.reach({0.0F, 200.0F}, {}));
    EXPECT_NEAR(arm.getPoints()[1].y, 30.0F, 1e-4F);
    EXPECT_NEAR(arm.getEnd().x, 0.0F, 1e-4F);
    EXPECT_NEAR(arm.getEnd().y, 60.0F, 1e-4F);
    EXPECT_TRUE(arm.reach({0.0F, 60.0F}, {}));
}

TEST_F(Chain2DTest, BendsItsJointsTowardThePole) {
    // The leg starts straight, so the pole alone decides the side of the knee, and it changes sides when the pole does.
    Chain2D leg({.lengths = {50.0F, 50.0F}});
    EXPECT_TRUE(leg.reach({60.0F, 0.0F}, {.pole = math::Vec2{30.0F, -100.0F}}));
    EXPECT_LT(leg.getPoints()[1].y, -20.0F);
    expectLengths(leg);

    EXPECT_TRUE(leg.reach({60.0F, 0.0F}, {.pole = math::Vec2{30.0F, 100.0F}}));
    EXPECT_GT(leg.getPoints()[1].y, 20.0F);

    // Without a pole the knee stays on the side it bends to.
    EXPECT_TRUE(leg.reach({70.0F, 10.0F}, {}));
    EXPECT_GT(leg.getPoints()[1].y, 10.0F);
}

TEST_F(Chain2DTest, KeepsItsLengthsWhenItsEndLiesOnTheTargetAlready) {
    // The joints of a zigzag lie on both sides of the line to its foot, so the pole mirrors one of them alone.
    Chain2D leg({.lengths = {50.0F, 50.0F, 50.0F}});
    leg.setPoint(1, {30.0F, 40.0F});
    leg.setPoint(2, {60.0F, 0.0F});
    leg.setPoint(3, {90.0F, 40.0F});
    EXPECT_TRUE(leg.reach({90.0F, 40.0F}, {.pole = math::Vec2{45.0F, -100.0F}, .iterations = 100}));
    expectLengths(leg);

    leg.setPoint(1, {200.0F, 0.0F});
    EXPECT_TRUE(leg.reach({90.0F, 40.0F}, {.iterations = 100}));
    expectLengths(leg);
}

TEST_F(Chain2DTest, FollowsAHeadWithinTheBendLimit) {
    Chain2D body({.root = {0.0F, 0.0F}, .lengths = std::vector<float>(12, 10.0F), .angle = math::Math::kPi, .maxBend = 0.4F});
    for (int step = 0; step < 240; ++step) {
        const float turn = static_cast<float>(step) * 0.08F;
        body.follow({std::cos(turn) * 60.0F, std::sin(turn) * 60.0F});
        ASSERT_LE(largestBend(body), 0.4F + 1e-3F) << "Step " << step;
    }

    EXPECT_NEAR(body.getRoot().x, std::cos(239.0F * 0.08F) * 60.0F, 1e-4F);
    expectLengths(body);

    // A point pushed aside keeps its place until the next follow pulls the lengths back from the head.
    body.setPoint(5, {0.0F, 999.0F});
    EXPECT_EQ(body.getPoints()[5], (math::Vec2{0.0F, 999.0F}));
    body.follow(body.getRoot());
    expectLengths(body);
    EXPECT_THROW(body.setPoint(13, {}), std::out_of_range);

    body.setRoot({500.0F, 0.0F});
    EXPECT_NEAR(math::Vec2::distance(body.getRoot(), {500.0F, 0.0F}), 0.0F, 1e-4F);
    expectLengths(body);
}

TEST_F(Chain2DTest, RefusesChainsWithoutSegmentsOrWithEmptyOnes) {
    EXPECT_THROW(Chain2D({}), std::invalid_argument);
    EXPECT_THROW(Chain2D({.lengths = {10.0F, 0.0F}}), std::invalid_argument);
    EXPECT_THROW(Chain2D({.lengths = {NAN}}), std::invalid_argument);
}

} // namespace haylen::animation2d
