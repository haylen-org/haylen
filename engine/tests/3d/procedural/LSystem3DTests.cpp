#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/procedural/LSystem3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Random.hpp"

namespace haylen::procedural3d {

class LSystem3DTest : public ::testing::Test {
  protected:
    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_LT(math::Vec3::distance(actual, expected), 1e-5F) << actual.x << ", " << actual.y << ", " << actual.z;
    }

    math::Random random{1};
};

// The system of Lindenmayer for the growth of algae, whose texts are as long as the numbers of Fibonacci.
TEST_F(LSystem3DTest, RewritesEverySymbolOfARoundAtOnce) {
    const LSystem3D::Options algae{.axiom = "A", .rules = {{'A', "AB"}, {'B', "A"}}, .rounds = 4};
    EXPECT_EQ(LSystem3D::expand(algae, random), "ABAABABA");

    std::size_t before = 1;
    std::size_t length = 2;
    for (int rounds = 2; rounds < 16; ++rounds) {
        const std::size_t next = before + length;
        before = length;
        length = next;
        EXPECT_EQ(LSystem3D::expand({.axiom = "A", .rules = algae.rules, .rounds = rounds}, random).size(), length) << rounds << " rounds.";
    }
}

// A branch in brackets turns left and takes shorter steps, and the trunk goes on from where it stood.
TEST_F(LSystem3DTest, DrawsBranchesFromWhereTheirBracketsOpen) {
    const TreeSkeleton3D tree = LSystem3D::grow({.axiom = "F[+FL]F", .rounds = 0, .angle = math::Math::kHalfPi, .step = 1.0F, .lengthScale = 0.5F}, random);
    ASSERT_EQ(tree.nodes.size(), 4U);
    expectNear(tree.nodes[1].position, {0.0F, 1.0F, 0.0F});
    expectNear(tree.nodes[2].position, {-0.5F, 1.0F, 0.0F});
    expectNear(tree.nodes[3].position, {0.0F, 2.0F, 0.0F});
    EXPECT_EQ(tree.nodes[2].parent, 1U);
    EXPECT_EQ(tree.nodes[3].parent, 1U);

    ASSERT_EQ(tree.leaves.size(), 1U);
    EXPECT_EQ(tree.leaves[0].node, 2U);
    expectNear(tree.leaves[0].direction, {-1.0F, 0.0F, 0.0F});
}

TEST_F(LSystem3DTest, RefusesBracketsWithoutTheirPair) {
    for (const std::string axiom : {"F[F", "F]F"}) {
        EXPECT_THROW(static_cast<void>(LSystem3D::grow({.axiom = axiom, .rounds = 0}, random)), std::invalid_argument) << axiom;
    }
}

} // namespace haylen::procedural3d
