#include "runtime/openxr/FaceShares.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <span>
#include <vector>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform::openxr {

class OpenXrFaceSharesTest : public ::testing::Test {
  protected:
    using Expression = haylen::xr::Face::Expression;

    // The weights of the contract of a face that makes every expression of the extension in full.
    static Face::Weights addAll(std::initializer_list<std::span<const FaceShares::Share>> tables) {
        const std::vector<float> full(128, 1.0F);
        Face::Weights weights{};
        for (const std::span<const FaceShares::Share> shares : tables) {
            FaceShares::add(shares, full, weights);
        }
        return weights;
    }

    // Checks that the face reaches every expression at its full weight, besides those that the extension does not track.
    static void expectWhole(const Face::Weights& weights, std::initializer_list<Expression> missing) {
        const std::vector<Expression> none(missing);
        for (std::size_t index = 0; index < weights.size(); ++index) {
            const Expression expression = static_cast<Expression>(index);
            const bool untracked = std::ranges::find(none, expression) != none.end();
            EXPECT_FLOAT_EQ(weights[index], untracked ? 0.0F : 1.0F) << core::EnumNames<Expression>::name(expression);
        }
    }
};

TEST_F(OpenXrFaceSharesTest, ReachesEachExpressionInFullFromTheExpressionsOfEachExtension) {
    expectWhole(addAll({FaceShares::getActionUnits(), FaceShares::getGaze()}), {Expression::TongueOut});
    expectWhole(addAll({FaceShares::getSimulation()}), {});
    // clang-format off
    expectWhole(addAll({FaceShares::getEyes(), FaceShares::getLips()}), {
        Expression::BrowDownLeft, Expression::BrowDownRight, Expression::BrowInnerUp, Expression::BrowOuterUpLeft, Expression::BrowOuterUpRight,
        Expression::CheekSquintLeft, Expression::CheekSquintRight, Expression::NoseSneerLeft, Expression::NoseSneerRight,
        Expression::MouthDimpleLeft, Expression::MouthDimpleRight, Expression::MouthStretchLeft, Expression::MouthStretchRight,
        Expression::MouthPressLeft, Expression::MouthPressRight, Expression::MouthShrugUpper,
    });
    // clang-format on
}

TEST_F(OpenXrFaceSharesTest, TurnsTheGazeToTheSideIntoTheGazeInAndOutOfEachEye) {
    std::vector<float> units(XR_FACE_EXPRESSION2_COUNT_FB, 0.0F);
    units[XR_FACE_EXPRESSION2_EYES_LOOK_LEFT_L_FB] = 0.8F;
    units[XR_FACE_EXPRESSION2_EYES_LOOK_LEFT_R_FB] = 0.6F;
    Face::Weights weights{};
    FaceShares::add(FaceShares::getGaze(), units, weights);
    EXPECT_FLOAT_EQ(weights[static_cast<std::size_t>(Expression::EyeLookOutLeft)], 0.8F);
    EXPECT_FLOAT_EQ(weights[static_cast<std::size_t>(Expression::EyeLookInRight)], 0.6F);
    EXPECT_FLOAT_EQ(weights[static_cast<std::size_t>(Expression::EyeLookInLeft)], 0.0F);
}

} // namespace haylen::platform::openxr
