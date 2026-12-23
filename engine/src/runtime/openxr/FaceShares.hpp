#pragma once

#include <openxr/openxr.h>

#include <cstdint>
#include <span>

#include "haylen/xr/Face.hpp"
#include "runtime/openxr/Face.hpp"

namespace haylen::platform::openxr {

// Turns the expressions of the extensions of the face into those of the contract, each of which adds the shares that it takes of the expressions of the extension, such as the puff of both cheeks from the puff of each one.
class FaceShares final {
  public:
    // How much of one expression of an extension, by its number, an expression of the contract takes.
    struct Share {
        haylen::xr::Face::Expression expression = haylen::xr::Face::Expression::BrowInnerUp;
        std::uint32_t from = 0;
        float amount = 1.0F;
    };

    // The shares of the action units of the face that `XR_FB_face_tracking2` and `XR_ANDROID_face_tracking` number alike, without the gaze, which each may lack, and the tongue, which each numbers its own way.
    [[nodiscard]] static std::span<const Share> getActionUnits() noexcept;

    // The shares of the gaze of the action units.
    [[nodiscard]] static std::span<const Share> getGaze() noexcept;

    // The shares of the expressions of the eyes and of the lips of `XR_HTC_facial_tracking`.
    [[nodiscard]] static std::span<const Share> getEyes() noexcept;
    [[nodiscard]] static std::span<const Share> getLips() noexcept;

    // The shares of `XR_BD_facial_simulation`, one for each expression of the contract.
    [[nodiscard]] static std::span<const Share> getSimulation() noexcept;

    // Adds the shares of the expressions of an extension to the weights of the contract.
    static void add(std::span<const Share> shares, std::span<const float> from, Face::Weights& weights) noexcept;
};

} // namespace haylen::platform::openxr
