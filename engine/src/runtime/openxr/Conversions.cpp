#include "runtime/openxr/Conversions.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::platform::openxr {

haylen::xr::SessionClient::Pose Conversions::toPose(const XrPosef& pose) noexcept {
    const math::Vec3 position{pose.position.x, pose.position.y, pose.position.z};
    const math::Quat orientation{pose.orientation.x, pose.orientation.y, pose.orientation.z, pose.orientation.w};
    return {.position = position, .orientation = orientation};
}

XrPosef Conversions::toXrPose(const haylen::xr::SessionClient::Pose& pose) noexcept {
    const XrQuaternionf orientation{.x = pose.orientation.x, .y = pose.orientation.y, .z = pose.orientation.z, .w = pose.orientation.w};
    const XrVector3f position{.x = pose.position.x, .y = pose.position.y, .z = pose.position.z};
    return {.orientation = orientation, .position = position};
}

math::Vec4 Conversions::toFov(const XrFovf& fov) noexcept {
    return {fov.angleLeft, fov.angleRight, fov.angleUp, fov.angleDown};
}

haylen::xr::SessionClient::Location Conversions::toLocation(XrSpaceLocationFlags flags, const XrPosef& pose, const haylen::xr::SessionClient::Pose& last) noexcept {
    constexpr XrSpaceLocationFlags kValid = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    constexpr XrSpaceLocationFlags kTracked = XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;
    if ((flags & kValid) != kValid) {
        return {.tracked = false, .pose = last};
    }

    return {.tracked = (flags & kTracked) == kTracked, .pose = toPose(pose)};
}

double Conversions::toSeconds(XrTime time) noexcept {
    return static_cast<double>(time) / 1e9;
}

XrDuration Conversions::toDuration(float seconds) noexcept {
    if (seconds <= 0.0F) {
        return XR_MIN_HAPTIC_DURATION;
    }

    return static_cast<XrDuration>(std::llround(std::min(static_cast<double>(seconds) * 1e9, kLongestPulse)));
}

XrReferenceSpaceType Conversions::toReferenceSpace(haylen::xr::SessionClient::Space space) noexcept {
    switch (space) {
    case haylen::xr::SessionClient::Space::Local:
        return XR_REFERENCE_SPACE_TYPE_LOCAL;
    case haylen::xr::SessionClient::Space::LocalFloor:
        return XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR_EXT;
    case haylen::xr::SessionClient::Space::Stage:
        return XR_REFERENCE_SPACE_TYPE_STAGE;
    case haylen::xr::SessionClient::Space::Unbounded:
        return XR_REFERENCE_SPACE_TYPE_UNBOUNDED_MSFT;
    case haylen::xr::SessionClient::Space::Viewer:
        break;
    }

    return XR_REFERENCE_SPACE_TYPE_VIEW;
}

std::optional<haylen::xr::SessionClient::Space> Conversions::toSpace(XrReferenceSpaceType type) noexcept {
    switch (type) {
    case XR_REFERENCE_SPACE_TYPE_LOCAL:
        return haylen::xr::SessionClient::Space::Local;
    case XR_REFERENCE_SPACE_TYPE_LOCAL_FLOOR_EXT:
        return haylen::xr::SessionClient::Space::LocalFloor;
    case XR_REFERENCE_SPACE_TYPE_STAGE:
        return haylen::xr::SessionClient::Space::Stage;
    case XR_REFERENCE_SPACE_TYPE_UNBOUNDED_MSFT:
        return haylen::xr::SessionClient::Space::Unbounded;
    case XR_REFERENCE_SPACE_TYPE_VIEW:
        return haylen::xr::SessionClient::Space::Viewer;
    default:
        return std::nullopt;
    }
}

std::optional<haylen::xr::SessionClient::BlendMode> Conversions::toBlendMode(XrEnvironmentBlendMode mode) noexcept {
    switch (mode) {
    case XR_ENVIRONMENT_BLEND_MODE_OPAQUE:
        return haylen::xr::SessionClient::BlendMode::Opaque;
    case XR_ENVIRONMENT_BLEND_MODE_ADDITIVE:
        return haylen::xr::SessionClient::BlendMode::Additive;
    case XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND:
        return haylen::xr::SessionClient::BlendMode::AlphaBlend;
    default:
        return std::nullopt;
    }
}

XrEnvironmentBlendMode Conversions::toXrBlendMode(haylen::xr::SessionClient::BlendMode mode) noexcept {
    switch (mode) {
    case haylen::xr::SessionClient::BlendMode::Additive:
        return XR_ENVIRONMENT_BLEND_MODE_ADDITIVE;
    case haylen::xr::SessionClient::BlendMode::AlphaBlend:
        return XR_ENVIRONMENT_BLEND_MODE_ALPHA_BLEND;
    case haylen::xr::SessionClient::BlendMode::Opaque:
        break;
    }

    return XR_ENVIRONMENT_BLEND_MODE_OPAQUE;
}

XrRect2Di Conversions::toImageRect(gpu::Api api, std::uint32_t imageHeight, std::int32_t left, std::int32_t top, const XrExtent2Di& size) noexcept {
    const bool fromBottom = api == gpu::Api::OpenGl || api == gpu::Api::OpenGlEs;
    const std::int32_t first = fromBottom ? static_cast<std::int32_t>(imageHeight) - top - size.height : top;
    return {.offset = {.x = left, .y = first}, .extent = size};
}

void Conversions::copyText(std::string_view text, std::span<char> target) noexcept {
    if (target.empty()) {
        return;
    }

    std::size_t length = std::min(text.size(), target.size() - 1);
    while (length < text.size() && length > 0 && (static_cast<unsigned char>(text[length]) & 0xC0U) == 0x80U) {
        --length;
    }

    std::memcpy(target.data(), text.data(), length);
    target[length] = '\0';
}

float Conversions::getPinch(const XrHandJointLocationEXT& thumbTip, const XrHandJointLocationEXT& indexTip) noexcept {
    const float x = thumbTip.pose.position.x - indexTip.pose.position.x;
    const float y = thumbTip.pose.position.y - indexTip.pose.position.y;
    const float z = thumbTip.pose.position.z - indexTip.pose.position.z;
    const float gap = std::sqrt((x * x) + (y * y) + (z * z)) - thumbTip.radius - indexTip.radius;
    return std::clamp(1.0F - (gap / kPinchReach), 0.0F, 1.0F);
}

} // namespace haylen::platform::openxr
