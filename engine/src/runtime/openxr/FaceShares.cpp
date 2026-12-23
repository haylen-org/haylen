#include "runtime/openxr/FaceShares.hpp"

#include <array>

namespace haylen::platform::openxr {

using Expression = haylen::xr::Face::Expression;

std::span<const FaceShares::Share> FaceShares::getActionUnits() noexcept {
    static constexpr std::array<Share, 51> kShares{{
        {Expression::BrowDownLeft, XR_FACE_EXPRESSION2_BROW_LOWERER_L_FB, 1.0F}, {Expression::BrowDownRight, XR_FACE_EXPRESSION2_BROW_LOWERER_R_FB, 1.0F}, {Expression::BrowInnerUp, XR_FACE_EXPRESSION2_INNER_BROW_RAISER_L_FB, 0.5F}, {Expression::BrowInnerUp, XR_FACE_EXPRESSION2_INNER_BROW_RAISER_R_FB, 0.5F}, {Expression::BrowOuterUpLeft, XR_FACE_EXPRESSION2_OUTER_BROW_RAISER_L_FB, 1.0F}, {Expression::BrowOuterUpRight, XR_FACE_EXPRESSION2_OUTER_BROW_RAISER_R_FB, 1.0F}, {Expression::CheekPuff, XR_FACE_EXPRESSION2_CHEEK_PUFF_L_FB, 0.5F}, {Expression::CheekPuff, XR_FACE_EXPRESSION2_CHEEK_PUFF_R_FB, 0.5F}, {Expression::CheekSquintLeft, XR_FACE_EXPRESSION2_CHEEK_RAISER_L_FB, 1.0F}, {Expression::CheekSquintRight, XR_FACE_EXPRESSION2_CHEEK_RAISER_R_FB, 1.0F}, {Expression::EyeBlinkLeft, XR_FACE_EXPRESSION2_EYES_CLOSED_L_FB, 1.0F}, {Expression::EyeBlinkRight, XR_FACE_EXPRESSION2_EYES_CLOSED_R_FB, 1.0F}, {Expression::EyeSquintLeft, XR_FACE_EXPRESSION2_LID_TIGHTENER_L_FB, 1.0F}, {Expression::EyeSquintRight, XR_FACE_EXPRESSION2_LID_TIGHTENER_R_FB, 1.0F}, {Expression::EyeWideLeft, XR_FACE_EXPRESSION2_UPPER_LID_RAISER_L_FB, 1.0F}, {Expression::EyeWideRight, XR_FACE_EXPRESSION2_UPPER_LID_RAISER_R_FB, 1.0F}, {Expression::JawForward, XR_FACE_EXPRESSION2_JAW_THRUST_FB, 1.0F}, {Expression::JawLeft, XR_FACE_EXPRESSION2_JAW_SIDEWAYS_LEFT_FB, 1.0F}, {Expression::JawRight, XR_FACE_EXPRESSION2_JAW_SIDEWAYS_RIGHT_FB, 1.0F}, {Expression::JawOpen, XR_FACE_EXPRESSION2_JAW_DROP_FB, 1.0F}, {Expression::MouthClose, XR_FACE_EXPRESSION2_LIPS_TOWARD_FB, 1.0F}, {Expression::MouthFunnel, XR_FACE_EXPRESSION2_LIP_FUNNELER_LB_FB, 0.25F}, {Expression::MouthFunnel, XR_FACE_EXPRESSION2_LIP_FUNNELER_LT_FB, 0.25F}, {Expression::MouthFunnel, XR_FACE_EXPRESSION2_LIP_FUNNELER_RB_FB, 0.25F}, {Expression::MouthFunnel, XR_FACE_EXPRESSION2_LIP_FUNNELER_RT_FB, 0.25F}, {Expression::MouthPucker, XR_FACE_EXPRESSION2_LIP_PUCKER_L_FB, 0.5F}, {Expression::MouthPucker, XR_FACE_EXPRESSION2_LIP_PUCKER_R_FB, 0.5F}, {Expression::MouthLeft, XR_FACE_EXPRESSION2_MOUTH_LEFT_FB, 1.0F}, {Expression::MouthRight, XR_FACE_EXPRESSION2_MOUTH_RIGHT_FB, 1.0F}, {Expression::MouthSmileLeft, XR_FACE_EXPRESSION2_LIP_CORNER_PULLER_L_FB, 1.0F}, {Expression::MouthSmileRight, XR_FACE_EXPRESSION2_LIP_CORNER_PULLER_R_FB, 1.0F}, {Expression::MouthFrownLeft, XR_FACE_EXPRESSION2_LIP_CORNER_DEPRESSOR_L_FB, 1.0F}, {Expression::MouthFrownRight, XR_FACE_EXPRESSION2_LIP_CORNER_DEPRESSOR_R_FB, 1.0F}, {Expression::MouthDimpleLeft, XR_FACE_EXPRESSION2_DIMPLER_L_FB, 1.0F}, {Expression::MouthDimpleRight, XR_FACE_EXPRESSION2_DIMPLER_R_FB, 1.0F}, {Expression::MouthStretchLeft, XR_FACE_EXPRESSION2_LIP_STRETCHER_L_FB, 1.0F}, {Expression::MouthStretchRight, XR_FACE_EXPRESSION2_LIP_STRETCHER_R_FB, 1.0F}, {Expression::MouthRollLower, XR_FACE_EXPRESSION2_LIP_SUCK_LB_FB, 0.5F}, {Expression::MouthRollLower, XR_FACE_EXPRESSION2_LIP_SUCK_RB_FB, 0.5F}, {Expression::MouthRollUpper, XR_FACE_EXPRESSION2_LIP_SUCK_LT_FB, 0.5F}, {Expression::MouthRollUpper, XR_FACE_EXPRESSION2_LIP_SUCK_RT_FB, 0.5F}, {Expression::MouthShrugLower, XR_FACE_EXPRESSION2_CHIN_RAISER_B_FB, 1.0F}, {Expression::MouthShrugUpper, XR_FACE_EXPRESSION2_CHIN_RAISER_T_FB, 1.0F}, {Expression::MouthPressLeft, XR_FACE_EXPRESSION2_LIP_PRESSOR_L_FB, 1.0F}, {Expression::MouthPressRight, XR_FACE_EXPRESSION2_LIP_PRESSOR_R_FB, 1.0F}, {Expression::MouthLowerDownLeft, XR_FACE_EXPRESSION2_LOWER_LIP_DEPRESSOR_L_FB, 1.0F}, {Expression::MouthLowerDownRight, XR_FACE_EXPRESSION2_LOWER_LIP_DEPRESSOR_R_FB, 1.0F}, {Expression::MouthUpperUpLeft, XR_FACE_EXPRESSION2_UPPER_LIP_RAISER_L_FB, 1.0F}, {Expression::MouthUpperUpRight, XR_FACE_EXPRESSION2_UPPER_LIP_RAISER_R_FB, 1.0F}, {Expression::NoseSneerLeft, XR_FACE_EXPRESSION2_NOSE_WRINKLER_L_FB, 1.0F}, {Expression::NoseSneerRight, XR_FACE_EXPRESSION2_NOSE_WRINKLER_R_FB, 1.0F},
    }};

    return kShares;
}

std::span<const FaceShares::Share> FaceShares::getGaze() noexcept {
    static constexpr std::array<Share, 8> kShares{{
        {Expression::EyeLookUpLeft, XR_FACE_EXPRESSION2_EYES_LOOK_UP_L_FB, 1.0F},
        {Expression::EyeLookUpRight, XR_FACE_EXPRESSION2_EYES_LOOK_UP_R_FB, 1.0F},
        {Expression::EyeLookDownLeft, XR_FACE_EXPRESSION2_EYES_LOOK_DOWN_L_FB, 1.0F},
        {Expression::EyeLookDownRight, XR_FACE_EXPRESSION2_EYES_LOOK_DOWN_R_FB, 1.0F},
        {Expression::EyeLookInLeft, XR_FACE_EXPRESSION2_EYES_LOOK_RIGHT_L_FB, 1.0F},
        {Expression::EyeLookInRight, XR_FACE_EXPRESSION2_EYES_LOOK_LEFT_R_FB, 1.0F},
        {Expression::EyeLookOutLeft, XR_FACE_EXPRESSION2_EYES_LOOK_LEFT_L_FB, 1.0F},
        {Expression::EyeLookOutRight, XR_FACE_EXPRESSION2_EYES_LOOK_RIGHT_R_FB, 1.0F},
    }};

    return kShares;
}

std::span<const FaceShares::Share> FaceShares::getEyes() noexcept {
    static constexpr std::array<Share, 14> kShares{{
        {Expression::EyeBlinkLeft, XR_EYE_EXPRESSION_LEFT_BLINK_HTC, 1.0F},
        {Expression::EyeWideLeft, XR_EYE_EXPRESSION_LEFT_WIDE_HTC, 1.0F},
        {Expression::EyeSquintLeft, XR_EYE_EXPRESSION_LEFT_SQUEEZE_HTC, 1.0F},
        {Expression::EyeLookDownLeft, XR_EYE_EXPRESSION_LEFT_DOWN_HTC, 1.0F},
        {Expression::EyeLookInLeft, XR_EYE_EXPRESSION_LEFT_IN_HTC, 1.0F},
        {Expression::EyeLookOutLeft, XR_EYE_EXPRESSION_LEFT_OUT_HTC, 1.0F},
        {Expression::EyeLookUpLeft, XR_EYE_EXPRESSION_LEFT_UP_HTC, 1.0F},
        {Expression::EyeBlinkRight, XR_EYE_EXPRESSION_RIGHT_BLINK_HTC, 1.0F},
        {Expression::EyeWideRight, XR_EYE_EXPRESSION_RIGHT_WIDE_HTC, 1.0F},
        {Expression::EyeSquintRight, XR_EYE_EXPRESSION_RIGHT_SQUEEZE_HTC, 1.0F},
        {Expression::EyeLookDownRight, XR_EYE_EXPRESSION_RIGHT_DOWN_HTC, 1.0F},
        {Expression::EyeLookInRight, XR_EYE_EXPRESSION_RIGHT_IN_HTC, 1.0F},
        {Expression::EyeLookOutRight, XR_EYE_EXPRESSION_RIGHT_OUT_HTC, 1.0F},
        {Expression::EyeLookUpRight, XR_EYE_EXPRESSION_RIGHT_UP_HTC, 1.0F},
    }};

    return kShares;
}

std::span<const FaceShares::Share> FaceShares::getLips() noexcept {
    static constexpr std::array<Share, 27> kShares{{
        {Expression::JawLeft, XR_LIP_EXPRESSION_JAW_LEFT_HTC, 1.0F}, {Expression::JawRight, XR_LIP_EXPRESSION_JAW_RIGHT_HTC, 1.0F}, {Expression::JawForward, XR_LIP_EXPRESSION_JAW_FORWARD_HTC, 1.0F}, {Expression::JawOpen, XR_LIP_EXPRESSION_JAW_OPEN_HTC, 1.0F}, {Expression::MouthClose, XR_LIP_EXPRESSION_MOUTH_APE_SHAPE_HTC, 1.0F}, {Expression::MouthLeft, XR_LIP_EXPRESSION_MOUTH_UPPER_LEFT_HTC, 0.5F}, {Expression::MouthLeft, XR_LIP_EXPRESSION_MOUTH_LOWER_LEFT_HTC, 0.5F}, {Expression::MouthRight, XR_LIP_EXPRESSION_MOUTH_UPPER_RIGHT_HTC, 0.5F}, {Expression::MouthRight, XR_LIP_EXPRESSION_MOUTH_LOWER_RIGHT_HTC, 0.5F}, {Expression::MouthFunnel, XR_LIP_EXPRESSION_MOUTH_UPPER_OVERTURN_HTC, 0.5F}, {Expression::MouthFunnel, XR_LIP_EXPRESSION_MOUTH_LOWER_OVERTURN_HTC, 0.5F}, {Expression::MouthPucker, XR_LIP_EXPRESSION_MOUTH_POUT_HTC, 1.0F}, {Expression::MouthSmileLeft, XR_LIP_EXPRESSION_MOUTH_SMILE_LEFT_HTC, 1.0F}, {Expression::MouthSmileRight, XR_LIP_EXPRESSION_MOUTH_SMILE_RIGHT_HTC, 1.0F}, {Expression::MouthFrownLeft, XR_LIP_EXPRESSION_MOUTH_SAD_LEFT_HTC, 1.0F}, {Expression::MouthFrownRight, XR_LIP_EXPRESSION_MOUTH_SAD_RIGHT_HTC, 1.0F}, {Expression::CheekPuff, XR_LIP_EXPRESSION_CHEEK_PUFF_LEFT_HTC, 0.5F}, {Expression::CheekPuff, XR_LIP_EXPRESSION_CHEEK_PUFF_RIGHT_HTC, 0.5F}, {Expression::MouthUpperUpLeft, XR_LIP_EXPRESSION_MOUTH_UPPER_UPLEFT_HTC, 1.0F}, {Expression::MouthUpperUpRight, XR_LIP_EXPRESSION_MOUTH_UPPER_UPRIGHT_HTC, 1.0F}, {Expression::MouthLowerDownLeft, XR_LIP_EXPRESSION_MOUTH_LOWER_DOWNLEFT_HTC, 1.0F}, {Expression::MouthLowerDownRight, XR_LIP_EXPRESSION_MOUTH_LOWER_DOWNRIGHT_HTC, 1.0F}, {Expression::MouthRollUpper, XR_LIP_EXPRESSION_MOUTH_UPPER_INSIDE_HTC, 1.0F}, {Expression::MouthRollLower, XR_LIP_EXPRESSION_MOUTH_LOWER_INSIDE_HTC, 1.0F}, {Expression::MouthShrugLower, XR_LIP_EXPRESSION_MOUTH_LOWER_OVERLAY_HTC, 1.0F}, {Expression::TongueOut, XR_LIP_EXPRESSION_TONGUE_LONGSTEP1_HTC, 0.5F}, {Expression::TongueOut, XR_LIP_EXPRESSION_TONGUE_LONGSTEP2_HTC, 0.5F},
    }};

    return kShares;
}

std::span<const FaceShares::Share> FaceShares::getSimulation() noexcept {
    static constexpr std::array<Share, 52> kShares{{
        {Expression::BrowDownLeft, XR_FACE_EXPRESSION_BROW_DROP_L_BD, 1.0F}, {Expression::BrowDownRight, XR_FACE_EXPRESSION_BROW_DROP_R_BD, 1.0F}, {Expression::BrowInnerUp, XR_FACE_EXPRESSION_BROW_INNER_UPWARDS_BD, 1.0F}, {Expression::BrowOuterUpLeft, XR_FACE_EXPRESSION_BROW_OUTER_UPWARDS_L_BD, 1.0F}, {Expression::BrowOuterUpRight, XR_FACE_EXPRESSION_BROW_OUTER_UPWARDS_R_BD, 1.0F}, {Expression::EyeBlinkLeft, XR_FACE_EXPRESSION_EYE_BLINK_L_BD, 1.0F}, {Expression::EyeLookDownLeft, XR_FACE_EXPRESSION_EYE_LOOK_DROP_L_BD, 1.0F}, {Expression::EyeLookInLeft, XR_FACE_EXPRESSION_EYE_LOOK_IN_L_BD, 1.0F}, {Expression::EyeLookOutLeft, XR_FACE_EXPRESSION_EYE_LOOK_OUT_L_BD, 1.0F}, {Expression::EyeLookUpLeft, XR_FACE_EXPRESSION_EYE_LOOK_UPWARDS_L_BD, 1.0F}, {Expression::EyeSquintLeft, XR_FACE_EXPRESSION_EYE_LOOK_SQUINT_L_BD, 1.0F}, {Expression::EyeWideLeft, XR_FACE_EXPRESSION_EYE_LOOK_WIDE_L_BD, 1.0F}, {Expression::EyeBlinkRight, XR_FACE_EXPRESSION_EYE_BLINK_R_BD, 1.0F}, {Expression::EyeLookDownRight, XR_FACE_EXPRESSION_EYE_LOOK_DROP_R_BD, 1.0F}, {Expression::EyeLookInRight, XR_FACE_EXPRESSION_EYE_LOOK_IN_R_BD, 1.0F}, {Expression::EyeLookOutRight, XR_FACE_EXPRESSION_EYE_LOOK_OUT_R_BD, 1.0F}, {Expression::EyeLookUpRight, XR_FACE_EXPRESSION_EYE_LOOK_UPWARDS_R_BD, 1.0F}, {Expression::EyeSquintRight, XR_FACE_EXPRESSION_EYE_LOOK_SQUINT_R_BD, 1.0F}, {Expression::EyeWideRight, XR_FACE_EXPRESSION_EYE_LOOK_WIDE_R_BD, 1.0F}, {Expression::NoseSneerLeft, XR_FACE_EXPRESSION_NOSE_SNEER_L_BD, 1.0F}, {Expression::NoseSneerRight, XR_FACE_EXPRESSION_NOSE_SNEER_R_BD, 1.0F}, {Expression::CheekPuff, XR_FACE_EXPRESSION_CHEEK_PUFF_BD, 1.0F}, {Expression::CheekSquintLeft, XR_FACE_EXPRESSION_CHEEK_SQUINT_L_BD, 1.0F}, {Expression::CheekSquintRight, XR_FACE_EXPRESSION_CHEEK_SQUINT_R_BD, 1.0F}, {Expression::MouthClose, XR_FACE_EXPRESSION_MOUTH_CLOSE_BD, 1.0F}, {Expression::MouthFunnel, XR_FACE_EXPRESSION_MOUTH_FUNNEL_BD, 1.0F}, {Expression::MouthPucker, XR_FACE_EXPRESSION_MOUTH_PUCKER_BD, 1.0F}, {Expression::MouthLeft, XR_FACE_EXPRESSION_MOUTH_L_BD, 1.0F}, {Expression::MouthRight, XR_FACE_EXPRESSION_MOUTH_R_BD, 1.0F}, {Expression::MouthSmileLeft, XR_FACE_EXPRESSION_MOUTH_SMILE_L_BD, 1.0F}, {Expression::MouthSmileRight, XR_FACE_EXPRESSION_MOUTH_SMILE_R_BD, 1.0F}, {Expression::MouthFrownLeft, XR_FACE_EXPRESSION_MOUTH_FROWN_L_BD, 1.0F}, {Expression::MouthFrownRight, XR_FACE_EXPRESSION_MOUTH_FROWN_R_BD, 1.0F}, {Expression::MouthDimpleLeft, XR_FACE_EXPRESSION_MOUTH_DIMPLE_L_BD, 1.0F}, {Expression::MouthDimpleRight, XR_FACE_EXPRESSION_MOUTH_DIMPLE_R_BD, 1.0F}, {Expression::MouthStretchLeft, XR_FACE_EXPRESSION_MOUTH_STRETCH_L_BD, 1.0F}, {Expression::MouthStretchRight, XR_FACE_EXPRESSION_MOUTH_STRETCH_R_BD, 1.0F}, {Expression::MouthRollLower, XR_FACE_EXPRESSION_MOUTH_ROLL_LOWER_BD, 1.0F}, {Expression::MouthRollUpper, XR_FACE_EXPRESSION_MOUTH_ROLL_UPPER_BD, 1.0F}, {Expression::MouthShrugLower, XR_FACE_EXPRESSION_MOUTH_SHRUG_LOWER_BD, 1.0F}, {Expression::MouthShrugUpper, XR_FACE_EXPRESSION_MOUTH_SHRUG_UPPER_BD, 1.0F}, {Expression::MouthPressLeft, XR_FACE_EXPRESSION_MOUTH_PRESS_L_BD, 1.0F}, {Expression::MouthPressRight, XR_FACE_EXPRESSION_MOUTH_PRESS_R_BD, 1.0F}, {Expression::MouthLowerDownLeft, XR_FACE_EXPRESSION_MOUTH_LOWER_DROP_L_BD, 1.0F}, {Expression::MouthLowerDownRight, XR_FACE_EXPRESSION_MOUTH_LOWER_DROP_R_BD, 1.0F}, {Expression::MouthUpperUpLeft, XR_FACE_EXPRESSION_MOUTH_UPPER_UPWARDS_L_BD, 1.0F}, {Expression::MouthUpperUpRight, XR_FACE_EXPRESSION_MOUTH_UPPER_UPWARDS_R_BD, 1.0F}, {Expression::JawForward, XR_FACE_EXPRESSION_JAW_FORWARD_BD, 1.0F}, {Expression::JawLeft, XR_FACE_EXPRESSION_JAW_L_BD, 1.0F}, {Expression::JawRight, XR_FACE_EXPRESSION_JAW_R_BD, 1.0F}, {Expression::JawOpen, XR_FACE_EXPRESSION_JAW_OPEN_BD, 1.0F}, {Expression::TongueOut, XR_FACE_EXPRESSION_TONGUE_OUT_BD, 1.0F},
    }};

    return kShares;
}

void FaceShares::add(std::span<const Share> shares, std::span<const float> from, Face::Weights& weights) noexcept {
    for (const Share& share : shares) {
        weights[static_cast<std::size_t>(share.expression)] += from[share.from] * share.amount;
    }
}

} // namespace haylen::platform::openxr
