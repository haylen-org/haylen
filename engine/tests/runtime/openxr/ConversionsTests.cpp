#include <gtest/gtest.h>

#include <array>

#include "runtime/openxr/Conversions.hpp"

namespace haylen::platform::openxr {

TEST(OpenXrConversionsTest, KeepsThePoseOfASpaceThatTheRuntimeKnowsAndTellsWhetherItTracksIt) {
    const XrPosef pose{.orientation = {.x = 0.0F, .y = 0.70710677F, .z = 0.0F, .w = 0.70710677F}, .position = {.x = 0.5F, .y = 1.6F, .z = -2.0F}};
    const XrSpaceLocationFlags valid = XR_SPACE_LOCATION_POSITION_VALID_BIT | XR_SPACE_LOCATION_ORIENTATION_VALID_BIT;
    const XrSpaceLocationFlags tracked = XR_SPACE_LOCATION_POSITION_TRACKED_BIT | XR_SPACE_LOCATION_ORIENTATION_TRACKED_BIT;

    const haylen::xr::SessionClient::Location seen = Conversions::toLocation(valid | tracked, pose);
    EXPECT_TRUE(seen.tracked);
    EXPECT_FLOAT_EQ(seen.pose.position.y, 1.6F);
    EXPECT_FLOAT_EQ(seen.pose.position.z, -2.0F);
    EXPECT_FLOAT_EQ(seen.pose.orientation.y, 0.70710677F);

    // A controller that leaves the view of the cameras keeps the place that the runtime infers for it.
    const haylen::xr::SessionClient::Location inferred = Conversions::toLocation(valid, pose);
    EXPECT_FALSE(inferred.tracked);
    EXPECT_FLOAT_EQ(inferred.pose.position.x, 0.5F);

    const haylen::xr::SessionClient::Location unknown = Conversions::toLocation(XR_SPACE_LOCATION_POSITION_VALID_BIT, pose);
    EXPECT_FALSE(unknown.tracked);
    EXPECT_FLOAT_EQ(unknown.pose.position.x, 0.0F);
    EXPECT_FLOAT_EQ(unknown.pose.orientation.w, 1.0F);

    // A controller that sleeps stays where it was seen last.
    const haylen::xr::SessionClient::Location lost = Conversions::toLocation(0, Conversions::kIdentity, seen.pose);
    EXPECT_FALSE(lost.tracked);
    EXPECT_FLOAT_EQ(lost.pose.position.y, 1.6F);
}

TEST(OpenXrConversionsTest, NamesEverySpaceOfTheEngineByAReferenceSpaceOfOpenXr) {
    const std::array spaces{haylen::xr::SessionClient::Space::Viewer, haylen::xr::SessionClient::Space::Local, haylen::xr::SessionClient::Space::LocalFloor, haylen::xr::SessionClient::Space::Stage, haylen::xr::SessionClient::Space::Unbounded};
    for (const haylen::xr::SessionClient::Space space : spaces) {
        EXPECT_EQ(Conversions::toSpace(Conversions::toReferenceSpace(space)), space);
    }

    EXPECT_FALSE(Conversions::toSpace(XR_REFERENCE_SPACE_TYPE_COMBINED_EYE_VARJO).has_value());
}

TEST(OpenXrConversionsTest, FindsTheUpperHalfOfAnImageWhereverItsGraphicsApiCountsTheRowsFrom) {
    const XrExtent2Di half{.width = 640, .height = 300};
    EXPECT_EQ(Conversions::toImageRect(gpu::Api::Vulkan, 600, 0, 0, half).offset.y, 0);
    EXPECT_EQ(Conversions::toImageRect(gpu::Api::Vulkan, 600, 0, 300, half).offset.y, 300);
    EXPECT_EQ(Conversions::toImageRect(gpu::Api::OpenGl, 600, 0, 0, half).offset.y, 300);
    EXPECT_EQ(Conversions::toImageRect(gpu::Api::OpenGlEs, 600, 0, 300, half).offset.y, 0);
}

TEST(OpenXrConversionsTest, PulsesForTheSecondsOfTheAppOrForTheShortestPulseOfTheMotor) {
    EXPECT_EQ(Conversions::toDuration(0.25F), 250'000'000);
    EXPECT_EQ(Conversions::toDuration(0.0F), XR_MIN_HAPTIC_DURATION);
    EXPECT_DOUBLE_EQ(Conversions::toSeconds(1'500'000'000), 1.5);
}

TEST(OpenXrConversionsTest, AHandPinchesFullyWhenTheTipsTouchAndNotAtAllPastTheReach) {
    const XrHandJointLocationEXT thumb{.locationFlags = 0, .pose = {.orientation = {.x = 0.0F, .y = 0.0F, .z = 0.0F, .w = 1.0F}, .position = {.x = 0.0F, .y = 0.0F, .z = 0.0F}}, .radius = 0.01F};
    XrHandJointLocationEXT index = thumb;

    index.pose.position.x = 0.02F;
    EXPECT_FLOAT_EQ(Conversions::getPinch(thumb, index), 1.0F);

    index.pose.position.x = 0.02F + (Conversions::kPinchReach / 2.0F);
    EXPECT_NEAR(Conversions::getPinch(thumb, index), 0.5F, 1e-5F);

    index.pose.position.x = 0.2F;
    EXPECT_FLOAT_EQ(Conversions::getPinch(thumb, index), 0.0F);
}

} // namespace haylen::platform::openxr
