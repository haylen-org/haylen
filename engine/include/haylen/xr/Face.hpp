#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// A face that a runtime or an extension tracks in the frame that the app updates, of the person who wears the headset or of the person whom the camera of a phone sees, with how far it makes each expression, where the head is in the space of the session and how sure the runtime is of the two halves of the face.
struct Face {
    // The 52 expressions that the face tracking of phones and headsets reports, by the names that this tracking gives them and that artists give the morph targets of faces, so the weights of a tracked face drive the targets of a model of the same names. The left and the right are those of the person.
    enum class Expression : std::uint8_t {
        EyeBlinkLeft,
        EyeLookDownLeft,
        EyeLookInLeft,
        EyeLookOutLeft,
        EyeLookUpLeft,
        EyeSquintLeft,
        EyeWideLeft,
        EyeBlinkRight,
        EyeLookDownRight,
        EyeLookInRight,
        EyeLookOutRight,
        EyeLookUpRight,
        EyeSquintRight,
        EyeWideRight,
        JawForward,
        JawLeft,
        JawRight,
        JawOpen,
        MouthClose,
        MouthFunnel,
        MouthPucker,
        MouthLeft,
        MouthRight,
        MouthSmileLeft,
        MouthSmileRight,
        MouthFrownLeft,
        MouthFrownRight,
        MouthDimpleLeft,
        MouthDimpleRight,
        MouthStretchLeft,
        MouthStretchRight,
        MouthRollLower,
        MouthRollUpper,
        MouthShrugLower,
        MouthShrugUpper,
        MouthPressLeft,
        MouthPressRight,
        MouthLowerDownLeft,
        MouthLowerDownRight,
        MouthUpperUpLeft,
        MouthUpperUpRight,
        BrowDownLeft,
        BrowDownRight,
        BrowInnerUp,
        BrowOuterUpLeft,
        BrowOuterUpRight,
        CheekPuff,
        CheekSquintLeft,
        CheekSquintRight,
        NoseSneerLeft,
        NoseSneerRight,
        TongueOut,
    };

    static constexpr std::size_t kExpressions = 52;

    bool tracked = false;

    // The middle of the head, with no turn for a face that looks upright along the negative z axis, untracked where the runtime reads the expressions alone.
    SessionClient::Location location{};

    float upperConfidence = 0.0F;
    float lowerConfidence = 0.0F;

    // How far the face makes each expression, from 0 to 1, in the order of `Expression`.
    std::array<float, kExpressions> weights{};

    [[nodiscard]] float getWeight(Expression expression) const noexcept {
        return weights[static_cast<std::size_t>(expression)];
    }

    // How sure the runtime is of the half of the face that makes the expression, the upper one for the eyes, the brows and the nose.
    [[nodiscard]] float getConfidence(Expression expression) const noexcept {
        const bool eyes = expression <= Expression::EyeWideRight;
        const bool brows = expression >= Expression::BrowDownLeft && expression <= Expression::BrowOuterUpRight;
        const bool nose = expression == Expression::NoseSneerLeft || expression == Expression::NoseSneerRight;
        return eyes || brows || nose ? upperConfidence : lowerConfidence;
    }
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::Face::Expression> : EnumTable<haylen::xr::Face::Expression> {
    static constexpr std::array<Entry, 52> kNames{{
        {"eyeBlinkLeft", Value::EyeBlinkLeft}, {"eyeLookDownLeft", Value::EyeLookDownLeft}, {"eyeLookInLeft", Value::EyeLookInLeft}, {"eyeLookOutLeft", Value::EyeLookOutLeft}, {"eyeLookUpLeft", Value::EyeLookUpLeft}, {"eyeSquintLeft", Value::EyeSquintLeft}, {"eyeWideLeft", Value::EyeWideLeft}, {"eyeBlinkRight", Value::EyeBlinkRight}, {"eyeLookDownRight", Value::EyeLookDownRight}, {"eyeLookInRight", Value::EyeLookInRight}, {"eyeLookOutRight", Value::EyeLookOutRight}, {"eyeLookUpRight", Value::EyeLookUpRight}, {"eyeSquintRight", Value::EyeSquintRight}, {"eyeWideRight", Value::EyeWideRight}, {"jawForward", Value::JawForward}, {"jawLeft", Value::JawLeft}, {"jawRight", Value::JawRight}, {"jawOpen", Value::JawOpen}, {"mouthClose", Value::MouthClose}, {"mouthFunnel", Value::MouthFunnel}, {"mouthPucker", Value::MouthPucker}, {"mouthLeft", Value::MouthLeft}, {"mouthRight", Value::MouthRight}, {"mouthSmileLeft", Value::MouthSmileLeft}, {"mouthSmileRight", Value::MouthSmileRight}, {"mouthFrownLeft", Value::MouthFrownLeft}, {"mouthFrownRight", Value::MouthFrownRight}, {"mouthDimpleLeft", Value::MouthDimpleLeft}, {"mouthDimpleRight", Value::MouthDimpleRight}, {"mouthStretchLeft", Value::MouthStretchLeft}, {"mouthStretchRight", Value::MouthStretchRight}, {"mouthRollLower", Value::MouthRollLower}, {"mouthRollUpper", Value::MouthRollUpper}, {"mouthShrugLower", Value::MouthShrugLower}, {"mouthShrugUpper", Value::MouthShrugUpper}, {"mouthPressLeft", Value::MouthPressLeft}, {"mouthPressRight", Value::MouthPressRight}, {"mouthLowerDownLeft", Value::MouthLowerDownLeft}, {"mouthLowerDownRight", Value::MouthLowerDownRight}, {"mouthUpperUpLeft", Value::MouthUpperUpLeft}, {"mouthUpperUpRight", Value::MouthUpperUpRight}, {"browDownLeft", Value::BrowDownLeft}, {"browDownRight", Value::BrowDownRight}, {"browInnerUp", Value::BrowInnerUp}, {"browOuterUpLeft", Value::BrowOuterUpLeft}, {"browOuterUpRight", Value::BrowOuterUpRight}, {"cheekPuff", Value::CheekPuff}, {"cheekSquintLeft", Value::CheekSquintLeft}, {"cheekSquintRight", Value::CheekSquintRight}, {"noseSneerLeft", Value::NoseSneerLeft}, {"noseSneerRight", Value::NoseSneerRight}, {"tongueOut", Value::TongueOut},
    }};
};

} // namespace haylen::core
