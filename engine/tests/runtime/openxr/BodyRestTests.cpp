#include "runtime/openxr/BodyRest.hpp"

#include <gtest/gtest.h>

#include <vector>

#include "haylen/math/Math.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::platform::openxr {

class OpenXrBodyRestTest : public ::testing::Test {
  protected:
    // A skeleton in the pose of a T that looks along positive z of its space, whose left lower arm has axes of its own.
    static std::vector<XrBodySkeletonJointFB> skeleton() {
        std::vector<XrBodySkeletonJointFB> joints(XR_BODY_JOINT_COUNT_FB);
        for (XrBodySkeletonJointFB& joint : joints) {
            joint.pose.orientation = {.x = 0.0F, .y = 0.0F, .z = 0.0F, .w = 1.0F};
        }

        joints[XR_BODY_JOINT_HIPS_FB].pose.position = {.x = 0.0F, .y = 1.0F, .z = 0.0F};
        joints[XR_BODY_JOINT_HEAD_FB].pose.position = {.x = 0.0F, .y = 1.6F, .z = 0.0F};
        joints[XR_BODY_JOINT_LEFT_ARM_UPPER_FB].pose.position = {.x = 0.2F, .y = 1.4F, .z = 0.0F};
        joints[XR_BODY_JOINT_RIGHT_ARM_UPPER_FB].pose.position = {.x = -0.2F, .y = 1.4F, .z = 0.0F};
        joints[XR_BODY_JOINT_LEFT_ARM_LOWER_FB].pose.orientation = toXr(getAxes());
        return joints;
    }

    static math::Quat getAxes() {
        return math::Quat::fromAxisAngle({1.0F, 0.0F, 0.0F}, math::Math::kPi / 2.0F);
    }

    static XrQuaternionf toXr(const math::Quat& value) {
        return {.x = value.x, .y = value.y, .z = value.z, .w = value.w};
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, 1e-5F);
        EXPECT_NEAR(actual.y, expected.y, 1e-5F);
        EXPECT_NEAR(actual.z, expected.z, 1e-5F);
    }
};

// A person who looks along negative z of the session in the pose of a T turned every joint of the skeleton halfway around, which the rest takes out whatever the axes of the joint are.
TEST_F(OpenXrBodyRestTest, TakesTheAxesOfEachJointAndTheWayThatTheSkeletonLooksOutOfItsTurn) {
    const std::vector<math::Quat> rest = BodyRest::read(skeleton());
    ASSERT_EQ(rest.size(), static_cast<std::size_t>(XR_BODY_JOINT_COUNT_FB));
    const math::Quat around = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi);

    const math::Quat hips = around * rest[XR_BODY_JOINT_HIPS_FB];
    expectNear(hips.rotate({1.0F, 2.0F, 3.0F}), {1.0F, 2.0F, 3.0F});
    const math::Quat arm = around * getAxes() * rest[XR_BODY_JOINT_LEFT_ARM_LOWER_FB];
    expectNear(arm.rotate({1.0F, 2.0F, 3.0F}), {1.0F, 2.0F, 3.0F});
}

} // namespace haylen::platform::openxr
