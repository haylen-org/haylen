#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/ExtensionProvider.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/TrackingClient.hpp"

namespace haylen::test {

// An extension of XR named `test` that a test adds as a plugin adds its extension. For the runtime `test` it asks for the feature `plane-detection`, which it requires, and the feature `hand-tracking`. Once a session starts it reads the handle `test.session`, and in every frame it publishes the right hand, pinching halfway with its joints 0.01 meters apart along x, the floor as a plane of 2 by 2 meters, a mesh of one triangle and the persistent anchor `kitchen`, or fails the frame once a test asks it to.
class TestXrExtension final : public xr::ExtensionProvider {
  public:
    [[nodiscard]] std::string_view getName() noexcept override {
        return "test";
    }

    void listFeatures(std::string_view runtime, xr::RuntimeClient::Mode, HaylenSink features) noexcept override {
        if (runtime != "test") {
            return;
        }

        const HaylenXrExtensionFeature planes = xr::ExtensionClient::Feature::toC({.name = "plane-detection", .required = true});
        const HaylenXrExtensionFeature hands = xr::ExtensionClient::Feature::toC({.name = "hand-tracking", .required = false});
        features.write(features.user, &planes);
        features.write(features.user, &hands);
    }

    void start(xr::SessionClient session, xr::TrackingClient published) override {
        ++starts;
        native = session.getNative("test.session");
        tracking = published;
    }

    void update(xr::SessionClient, const xr::SessionClient::Frame&) override {
        if (failure) {
            throw core::ContractError(HAYLEN_RESULT_FAILED, *failure);
        }

        ++updates;
        std::array<HaylenXrTrackingJoint, xr::Hand::kJoints> joints{};
        for (std::size_t index = 0; index < joints.size(); ++index) {
            const xr::SessionClient::Pose pose{.position = math::Vec3{static_cast<float>(index) * 0.01F, 1.0F, -0.3F}, .orientation = math::Quat::identity()};
            joints[index] = xr::TrackingClient::Joint::toC({.location = {.tracked = true, .pose = pose}, .radius = 0.008F});
        }

        tracking->setHand({.handedness = xr::SessionClient::Handedness::Right, .pinch = 0.5F}, joints);
        const std::array<HaylenVec2, 4> floor{core::ContractValues::toC(math::Vec2{-1.0F, -1.0F}), core::ContractValues::toC(math::Vec2{1.0F, -1.0F}), core::ContractValues::toC(math::Vec2{1.0F, 1.0F}), core::ContractValues::toC(math::Vec2{-1.0F, 1.0F})};
        tracking->setPlane({.id = 7, .pose = {.orientation = math::Quat::identity()}, .alignment = xr::TrackingClient::PlaneAlignment::Horizontal, .label = "floor"}, floor);
        const std::array<HaylenVec3, 3> corners{core::ContractValues::toC(math::Vec3{0.0F, 0.0F, 0.0F}), core::ContractValues::toC(math::Vec3{1.0F, 0.0F, 0.0F}), core::ContractValues::toC(math::Vec3{0.0F, 1.0F, 0.0F})};
        const std::array<std::uint32_t, 3> triangle{0, 1, 2};
        tracking->setMesh({.id = 7, .pose = {.orientation = math::Quat::identity()}, .label = "wall"}, corners, triangle);
        tracking->setAnchor({.id = 7, .location = {.tracked = true, .pose = {.position = math::Vec3{2.0F, 0.0F, -1.0F}, .orientation = math::Quat::identity()}}, .persistentId = "kitchen"});
    }

    void stop(xr::SessionClient) noexcept override {
        ++stops;
        tracking.reset();
    }

    int starts = 0;
    int updates = 0;
    int stops = 0;
    std::uint64_t native = 0;

    // Makes every later frame fail with the sentence.
    std::optional<std::string> failure;

  private:
    std::optional<xr::TrackingClient> tracking;
};

} // namespace haylen::test
