#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/gpu/Api.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::platform::openxr {

// Turns the values of OpenXR into those of the contract of XR and back, with the same axes, units and order of rotation, since both follow the right-handed axes with `y` up of the engine in meters.
class Conversions final {
  public:
    // The distance between the tips of the thumb and of the index finger, past their radii, at which a hand pinches no longer, in meters.
    static constexpr float kPinchReach = 0.04F;

    // The pose of the origin, with no turn.
    static constexpr XrPosef kIdentity{.orientation = {.x = 0.0F, .y = 0.0F, .z = 0.0F, .w = 1.0F}, .position = {.x = 0.0F, .y = 0.0F, .z = 0.0F}};

    [[nodiscard]] static haylen::xr::SessionClient::Pose toPose(const XrPosef& pose) noexcept;
    [[nodiscard]] static XrPosef toXrPose(const haylen::xr::SessionClient::Pose& pose) noexcept;

    // The field of view as the angles of its left, right, top and bottom edges in radians, as the views of the contract hold it.
    [[nodiscard]] static math::Vec4 toFov(const XrFovf& fov) noexcept;

    // A pose is tracked when the runtime tracks both its position and its orientation, and a pose that the runtime does not know keeps the place that it had last, the origin for one that had none.
    [[nodiscard]] static haylen::xr::SessionClient::Location toLocation(XrSpaceLocationFlags flags, const XrPosef& pose, const haylen::xr::SessionClient::Pose& last = {}) noexcept;

    [[nodiscard]] static double toSeconds(XrTime time) noexcept;

    // The nanoseconds of a pulse, the shortest pulse of the motor for 0 seconds.
    [[nodiscard]] static XrDuration toDuration(float seconds) noexcept;

    [[nodiscard]] static XrReferenceSpaceType toReferenceSpace(haylen::xr::SessionClient::Space space) noexcept;

    // The space of the engine of a reference space of OpenXR, or nothing for a space that the engine does not name.
    [[nodiscard]] static std::optional<haylen::xr::SessionClient::Space> toSpace(XrReferenceSpaceType type) noexcept;

    [[nodiscard]] static std::optional<haylen::xr::SessionClient::BlendMode> toBlendMode(XrEnvironmentBlendMode mode) noexcept;
    [[nodiscard]] static XrEnvironmentBlendMode toXrBlendMode(haylen::xr::SessionClient::BlendMode mode) noexcept;

    // The part of an image that starts `top` rows under its upper edge, which OpenXR counts from the lower edge for the images of OpenGL and of OpenGL ES and from the upper edge for those of every other graphics API.
    [[nodiscard]] static XrRect2Di toImageRect(gpu::Api api, std::uint32_t imageHeight, std::int32_t left, std::int32_t top, const XrExtent2Di& size) noexcept;

    // Copies the whole characters of a text of UTF-8 that fit into a name of OpenXR, which ends with a zero byte, such as the name of an action.
    static void copyText(std::string_view text, std::span<char> target) noexcept;

    // How much a hand pinches, from 0 for apart to 1 for touching, by the gap between the tips of the thumb and of the index finger past their radii.
    [[nodiscard]] static float getPinch(const XrHandJointLocationEXT& thumbTip, const XrHandJointLocationEXT& indexTip) noexcept;

  private:
    // The nanoseconds that a duration of OpenXR holds with room to spare, which no pulse outlasts.
    static constexpr double kLongestPulse = 1e18;
};

} // namespace haylen::platform::openxr
