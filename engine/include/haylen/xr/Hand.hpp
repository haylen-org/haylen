#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::xr {

// A hand of the person that a runtime or an extension tracks in the frame that the app updates, with the 26 joints of the hand skeleton of XR in the space of the session, how far the hand pinches and the ray that it aims with.
struct Hand {
    // The joints of the hand skeleton of XR, in its order.
    enum class Joint : std::uint8_t {
        Palm,
        Wrist,
        ThumbMetacarpal,
        ThumbProximal,
        ThumbDistal,
        ThumbTip,
        IndexMetacarpal,
        IndexProximal,
        IndexIntermediate,
        IndexDistal,
        IndexTip,
        MiddleMetacarpal,
        MiddleProximal,
        MiddleIntermediate,
        MiddleDistal,
        MiddleTip,
        RingMetacarpal,
        RingProximal,
        RingIntermediate,
        RingDistal,
        RingTip,
        LittleMetacarpal,
        LittleProximal,
        LittleIntermediate,
        LittleDistal,
        LittleTip,
    };

    static constexpr std::size_t kJoints = 26;

    // The bones between the joints, each from the joint nearer the wrist to the one nearer the tip of its finger.
    static constexpr std::array<std::pair<Joint, Joint>, 24> kBones{{
        {Joint::Wrist, Joint::ThumbMetacarpal}, {Joint::ThumbMetacarpal, Joint::ThumbProximal}, {Joint::ThumbProximal, Joint::ThumbDistal}, {Joint::ThumbDistal, Joint::ThumbTip}, {Joint::Wrist, Joint::IndexMetacarpal}, {Joint::IndexMetacarpal, Joint::IndexProximal}, {Joint::IndexProximal, Joint::IndexIntermediate}, {Joint::IndexIntermediate, Joint::IndexDistal}, {Joint::IndexDistal, Joint::IndexTip}, {Joint::Wrist, Joint::MiddleMetacarpal}, {Joint::MiddleMetacarpal, Joint::MiddleProximal}, {Joint::MiddleProximal, Joint::MiddleIntermediate}, {Joint::MiddleIntermediate, Joint::MiddleDistal}, {Joint::MiddleDistal, Joint::MiddleTip}, {Joint::Wrist, Joint::RingMetacarpal}, {Joint::RingMetacarpal, Joint::RingProximal}, {Joint::RingProximal, Joint::RingIntermediate}, {Joint::RingIntermediate, Joint::RingDistal}, {Joint::RingDistal, Joint::RingTip}, {Joint::Wrist, Joint::LittleMetacarpal}, {Joint::LittleMetacarpal, Joint::LittleProximal}, {Joint::LittleProximal, Joint::LittleIntermediate}, {Joint::LittleIntermediate, Joint::LittleDistal}, {Joint::LittleDistal, Joint::LittleTip},
    }};

    SessionClient::Handedness handedness = SessionClient::Handedness::None;
    bool tracked = false;
    float pinch = 0.0F;
    SessionClient::Location aim{};
    std::array<TrackingClient::Joint, kJoints> joints{};

    [[nodiscard]] const TrackingClient::Joint& getJoint(Joint joint) const noexcept {
        return joints[static_cast<std::size_t>(joint)];
    }
};

} // namespace haylen::xr

namespace haylen::core {

template <> struct EnumNames<haylen::xr::Hand::Joint> : EnumTable<haylen::xr::Hand::Joint> {
    static constexpr std::array<Entry, 26> kNames{{
        {"palm", Value::Palm}, {"wrist", Value::Wrist}, {"thumbMetacarpal", Value::ThumbMetacarpal}, {"thumbProximal", Value::ThumbProximal}, {"thumbDistal", Value::ThumbDistal}, {"thumbTip", Value::ThumbTip}, {"indexMetacarpal", Value::IndexMetacarpal}, {"indexProximal", Value::IndexProximal}, {"indexIntermediate", Value::IndexIntermediate}, {"indexDistal", Value::IndexDistal}, {"indexTip", Value::IndexTip}, {"middleMetacarpal", Value::MiddleMetacarpal}, {"middleProximal", Value::MiddleProximal}, {"middleIntermediate", Value::MiddleIntermediate}, {"middleDistal", Value::MiddleDistal}, {"middleTip", Value::MiddleTip}, {"ringMetacarpal", Value::RingMetacarpal}, {"ringProximal", Value::RingProximal}, {"ringIntermediate", Value::RingIntermediate}, {"ringDistal", Value::RingDistal}, {"ringTip", Value::RingTip}, {"littleMetacarpal", Value::LittleMetacarpal}, {"littleProximal", Value::LittleProximal}, {"littleIntermediate", Value::LittleIntermediate}, {"littleDistal", Value::LittleDistal}, {"littleTip", Value::LittleTip},
    }};
};

} // namespace haylen::core
