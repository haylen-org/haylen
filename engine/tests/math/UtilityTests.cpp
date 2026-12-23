#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <stdexcept>
#include <vector>

#include "haylen/math/Noise2D.hpp"
#include "haylen/math/PoissonDisk2D.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/ShuffleBag.hpp"
#include "haylen/math/Spring.hpp"
#include "haylen/math/WeightedChoice.hpp"
#include "math/HalfFloat.hpp"

namespace haylen::math {

// The halves that shapes keep their softness and margin in read back as the values they stored, to the precision of a half.
TEST(HalfFloatTest, ReadsBackTheValuesItStores) {
    for (const float value : {0.0F, 0.00003F, 0.5F, 1.0F, 1.5F, 24.0F, 1000.25F, 65504.0F}) {
        EXPECT_NEAR(HalfFloat::toFloat(HalfFloat::fromFloat(value)), value, value / 1024.0F + 0.0000001F);
    }
}

// The colors that a texture of Display P3 takes outside sRGB hold channels below 0, which keep their sign and their size.
TEST(HalfFloatTest, KeepsTheSignOfNegativeValues) {
    for (const float value : {-0.00003F, -0.25F, -1.5F, -65504.0F}) {
        EXPECT_NEAR(HalfFloat::toFloat(HalfFloat::fromFloat(value)), value, -value / 1024.0F + 0.0000001F);
    }

    EXPECT_EQ(HalfFloat::fromFloat(-2.0F), HalfFloat::fromFloat(2.0F) | HalfFloat::kSign);
}

// A file of light keeps what is infinite or not a number, which a texture clamps.
TEST(HalfFloatTest, KeepsWhatIsNotFiniteOnlyWhenAsked) {
    EXPECT_EQ(HalfFloat::fromAnyFloat(std::numeric_limits<float>::infinity()), HalfFloat::kInfinite);
    EXPECT_EQ(HalfFloat::fromAnyFloat(-std::numeric_limits<float>::infinity()), HalfFloat::kInfinite | HalfFloat::kSign);
    EXPECT_EQ(HalfFloat::fromAnyFloat(std::numeric_limits<float>::quiet_NaN()), HalfFloat::kNotANumber);
    EXPECT_EQ(HalfFloat::fromAnyFloat(-1.5F), HalfFloat::fromFloat(-1.5F));
    EXPECT_EQ(HalfFloat::fromFloat(std::numeric_limits<float>::infinity()), HalfFloat::fromFloat(HalfFloat::kLargest));
}

TEST(SpringTest, ReachesTheTargetWithoutOvershooting) {
    Spring spring(0.0F, 0.25F);
    float previous = 0.0F;
    for (int frame = 0; frame < 120; ++frame) {
        const float value = spring.update(10.0F, 1.0F / 60.0F);
        EXPECT_GE(value, previous);
        EXPECT_LE(value, 10.0F);
        previous = value;
    }

    EXPECT_NEAR(spring.getValue(), 10.0F, 0.01F);

    // Frame rate barely changes the path.
    Spring fast(0.0F, 0.25F);
    Spring slow(0.0F, 0.25F);
    for (int frame = 0; frame < 30; ++frame) {
        static_cast<void>(fast.update(10.0F, 1.0F / 120.0F));
        static_cast<void>(fast.update(10.0F, 1.0F / 120.0F));
        static_cast<void>(slow.update(10.0F, 1.0F / 60.0F));
    }

    EXPECT_NEAR(fast.getValue(), slow.getValue(), 0.05F);

    spring.setSmoothTime(0.0F);
    EXPECT_GT(spring.getSmoothTime(), 0.0F);
    spring.setValue(3.0F);
    spring.setVelocity(1.0F);
    EXPECT_EQ(spring.update(3.0F, 0.0F), 3.0F);
    EXPECT_EQ(spring.getVelocity(), 1.0F);
}

TEST(SpringTest, KicksMoveASpringThatRestsOnItsTarget) {
    Spring kicked(2.0F, 0.25F);
    kicked.setVelocity(-5.0F);
    EXPECT_LT(kicked.update(2.0F, 1.0F / 60.0F), 2.0F);
    EXPECT_LT(kicked.getVelocity(), 0.0F);
}

TEST(SpringTest, DampsVectors) {
    Vec2 velocity{};
    Vec2 position{};
    for (int frame = 0; frame < 180; ++frame) {
        position = Spring::smoothDamp(position, {30.0F, -40.0F}, velocity, 0.3F, 1.0F / 60.0F);
    }

    EXPECT_NEAR(position.x, 30.0F, 0.01F);
    EXPECT_NEAR(position.y, -40.0F, 0.01F);

    // A huge step lands on the target and stops there.
    Vec2 jump{};
    EXPECT_NEAR(Spring::smoothDamp(Vec2{}, {5.0F, 0.0F}, jump, 0.1F, 100.0F).x, 5.0F, 1e-4F);
    EXPECT_LT(jump.getLength(), 1e-3F);

    // A step without time changes nothing.
    Vec2 still{3.0F, 0.0F};
    EXPECT_EQ(Spring::smoothDamp(Vec2{1.0F, 2.0F}, {5.0F, 0.0F}, still, 0.3F, 0.0F), Vec2(1.0F, 2.0F));
    EXPECT_EQ(still, Vec2(3.0F, 0.0F));
}

// A spring that rushes at its target would pass it within one step, so it rests on the target instead.
TEST(SpringTest, StopsOnTheTargetInsteadOfPassingIt) {
    float velocity = 1000.0F;
    EXPECT_EQ(Spring::smoothDamp(0.0F, 10.0F, velocity, 0.25F, 1.0F / 60.0F), 10.0F);
    EXPECT_EQ(velocity, 0.0F);

    Vec2 rushing{1000.0F, 0.0F};
    EXPECT_EQ(Spring::smoothDamp(Vec2{}, {10.0F, 0.0F}, rushing, 0.25F, 1.0F / 60.0F), Vec2(10.0F, 0.0F));
    EXPECT_TRUE(rushing.isZero());
}

TEST(ShuffleBagTest, DealsEveryItemOncePerRound) {
    const std::array<std::uint32_t, 3> counts{1, 2, 3};
    ShuffleBag bag(counts);
    Random random(3);
    EXPECT_EQ(bag.size(), 6U);

    for (int round = 0; round < 5; ++round) {
        std::array<int, 3> seen{};
        for (int draw = 0; draw < 6; ++draw) {
            ++seen[bag.next(random)];
        }

        EXPECT_EQ(seen, (std::array<int, 3>{1, 2, 3}));
        EXPECT_EQ(bag.getRemaining(), 0U);
    }

    static_cast<void>(bag.next(random));
    bag.refill();
    EXPECT_EQ(bag.getRemaining(), 6U);
    EXPECT_THROW(ShuffleBag(std::array<std::uint32_t, 2>{0, 0}), std::invalid_argument);
}

TEST(WeightedChoiceTest, PicksInProportionToTheWeights) {
    const std::array<float, 4> weights{1.0F, 0.0F, 3.0F, 6.0F};
    const WeightedChoice choice(weights);
    EXPECT_FLOAT_EQ(choice.getProbability(3), 0.6F);
    EXPECT_EQ(choice.getProbability(9), 0.0F);

    Random random(11);
    std::array<int, 4> counts{};
    for (int pick = 0; pick < 100000; ++pick) {
        ++counts[choice.pick(random)];
    }

    EXPECT_EQ(counts[1], 0);
    EXPECT_NEAR(counts[0] / 100000.0, 0.1, 0.01);
    EXPECT_NEAR(counts[2] / 100000.0, 0.3, 0.01);
    EXPECT_NEAR(counts[3] / 100000.0, 0.6, 0.01);

    EXPECT_THROW(WeightedChoice(std::array<float, 0>{}), std::invalid_argument);
    EXPECT_THROW(WeightedChoice(std::array<float, 2>{1.0F, -1.0F}), std::invalid_argument);
    EXPECT_THROW(WeightedChoice(std::array<float, 1>{0.0F}), std::invalid_argument);
}

} // namespace haylen::math
