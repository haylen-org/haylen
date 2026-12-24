#include <gtest/gtest.h>

#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Rig.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::xr {

// The rig of an XR session, which moves the space of the session through the world around the head of the person, whom the test runtime places at x 1 and 1.6 meters up, looking along negative z, in the first frame.
class RigTest : public ::testing::Test {
  protected:
    // Opens an immersive session in the space `local` that runs and has drawn its first frame.
    void open() {
        fixture.engine().getClient<RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
        runtime.grant(Session::Mode::ImmersiveVr);
        // clang-format off
        fixture.engine().getService<Xr>().requestSession({.mode = Session::Mode::ImmersiveVr}, {}, [this](Xr::Opening opening) {
            session = std::move(opening.session);
        });
        // clang-format on
        ASSERT_NE(runtime.getSession(), nullptr);
        runtime.getSession()->report(Session::State::Focused);
        ASSERT_NE(session, nullptr);
        fixture.frames(1);
    }

    // The head of the person in the world.
    [[nodiscard]] Session::Pose getHead(const Rig& rig) const {
        const std::optional<Session::Pose> head = rig.getViewerPose(*session);
        if (!head) {
            throw std::logic_error("The session of the test has no head.");
        }

        return *head;
    }

    static void expectNear(math::Vec3 actual, math::Vec3 expected) {
        EXPECT_NEAR(actual.x, expected.x, 1e-4F);
        EXPECT_NEAR(actual.y, expected.y, 1e-4F);
        EXPECT_NEAR(actual.z, expected.z, 1e-4F);
    }

    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    std::shared_ptr<Session> session;
};

// A turn keeps the head in place and turns where it looks, a move follows where the head looks along the floor, a teleport puts the feet on a point, and a calibration lifts the eyes to the height of the app.
TEST_F(RigTest, TurnsMovesAndTeleportsThePersonAroundTheHead) {
    ASSERT_NO_FATAL_FAILURE(open());
    Rig rig({.eyeHeight = 1.2F});
    expectNear(getHead(rig).position, {1.0F, 1.6F, 0.0F});

    rig.turn(*session, math::Math::kHalfPi);
    expectNear(getHead(rig).position, {1.0F, 1.6F, 0.0F});
    expectNear(getHead(rig).orientation.rotate(math::Vec3::forward()), {-1.0F, 0.0F, 0.0F});

    rig.move(*session, {0.0F, 1.0F}, 0.5F);
    expectNear(getHead(rig).position, {0.0F, 1.6F, 0.0F});
    rig.move(*session, {3.0F, 0.0F}, 0.5F);
    expectNear(getHead(rig).position, {0.0F, 1.6F, -1.0F});

    rig.teleport(*session, {5.0F, 2.0F, 5.0F}, 0.0F);
    expectNear(getHead(rig).position, {5.0F, 3.6F, 5.0F});
    expectNear(getHead(rig).orientation.rotate(math::Vec3::forward()), math::Vec3::forward());

    rig.calibrateHeight(*session);
    expectNear(getHead(rig).position, {5.0F, 3.2F, 5.0F});

    rig.recenter(*session, {0.0F, 0.0F, 0.0F}, math::Math::kPi, Rig::Posture::Standing);
    expectNear(getHead(rig).position, {0.0F, 1.2F, 0.0F});
    expectNear(getHead(rig).orientation.rotate(math::Vec3::forward()), {0.0F, 0.0F, 1.0F});
    expectNear(rig.toWorld({.position = {1.0F, 1.6F, 0.0F}, .orientation = math::Quat::identity()}).position, getHead(rig).position);
}

// A turn in steps turns once for each push of the stick past its threshold, smooth turns and moves raise the vignette, which fades out once the motion stops, and reduced motion turns only in steps and raises the vignette at once.
TEST_F(RigTest, TurnsInStepsAndDarkensTheEdgesWhileThePersonMovesSmoothly) {
    ASSERT_NO_FATAL_FAILURE(open());
    Rig rig;
    rig.updateTurn(*session, 0.8F, 0.016F);
    EXPECT_NEAR(rig.getYaw(), -math::Math::kPi / 6.0F, 1e-5F);
    rig.updateTurn(*session, 1.0F, 0.016F);
    EXPECT_NEAR(rig.getYaw(), -math::Math::kPi / 6.0F, 1e-5F);
    rig.updateTurn(*session, 0.1F, 0.016F);
    rig.updateTurn(*session, -0.9F, 0.016F);
    EXPECT_NEAR(rig.getYaw(), 0.0F, 1e-5F);
    rig.update(0.016F);
    EXPECT_FLOAT_EQ(rig.getVignette(), 0.0F);

    rig.setOptions({.turning = Rig::Turning::Smooth});
    rig.updateTurn(*session, 0.5F, 1.0F);
    EXPECT_NEAR(rig.getYaw(), -math::Math::kHalfPi * 0.5F, 1e-5F);
    rig.update(0.1F);
    EXPECT_NEAR(rig.getVignette(), 0.3F, 1e-5F);
    rig.move(*session, {0.0F, 1.0F}, 0.1F);
    rig.update(0.1F);
    EXPECT_NEAR(rig.getVignette(), 0.6F, 1e-5F);
    rig.update(1.0F);
    EXPECT_FLOAT_EQ(rig.getVignette(), 0.0F);

    rig.setReducedMotion(true);
    rig.updateTurn(*session, 0.5F, 1.0F);
    EXPECT_NEAR(rig.getYaw(), -math::Math::kHalfPi * 0.5F, 1e-5F);
    rig.move(*session, {0.0F, 0.1F}, 0.1F);
    rig.update(0.016F);
    EXPECT_FLOAT_EQ(rig.getVignette(), 0.6F);
    EXPECT_THROW(rig.update(-1.0F), std::invalid_argument);
    EXPECT_THROW(rig.setOptions({.vignetteStrength = 2.0F}), std::invalid_argument);
}

// A person who looks at their feet, or a little past them, still walks ahead, and so does one who looks at the sky.
TEST_F(RigTest, WalksAheadWhileTheHeadLooksStraightDownOrUp) {
    ASSERT_NO_FATAL_FAILURE(open());
    for (const float pitch : {-1.4F, -math::Math::kHalfPi, -1.65F, math::Math::kHalfPi, 1.65F}) {
        Rig rig;
        rig.setYaw(math::Math::kHalfPi);
        runtime.headTurn = math::Quat::fromAxisAngle(math::Vec3::right(), pitch);
        fixture.frames(1);
        const math::Vec3 before = getHead(rig).position;
        rig.move(*session, {0.0F, 1.0F}, 0.5F);
        expectNear(getHead(rig).position, before + math::Vec3{-1.0F, 0.0F, 0.0F});
    }
}

// A number that is not finite, such as the direction of a stick that an app divided by a length of 0, would leave the person nowhere for the rest of the session.
TEST_F(RigTest, StaysWhereItIsAfterANumberThatIsNotFinite) {
    ASSERT_NO_FATAL_FAILURE(open());
    constexpr float kNone = std::numeric_limits<float>::quiet_NaN();
    Rig rig;
    EXPECT_THROW(rig.move(*session, {kNone, 0.0F}, 0.5F), std::invalid_argument);
    EXPECT_THROW(rig.updateTurn(*session, kNone, 0.5F), std::invalid_argument);
    EXPECT_THROW(rig.turn(*session, kNone), std::invalid_argument);
    EXPECT_THROW(rig.teleport(*session, {kNone, 0.0F, 0.0F}, 1.0F), std::invalid_argument);
    EXPECT_THROW(rig.recenter(*session, {4.0F, 0.0F, 0.0F}, kNone, Rig::Posture::Seated), std::invalid_argument);
    EXPECT_THROW(rig.setPosition({0.0F, kNone, 0.0F}), std::invalid_argument);
    EXPECT_THROW(rig.setYaw(kNone), std::invalid_argument);
    EXPECT_THROW(rig.setHeightOffset(kNone), std::invalid_argument);
    expectNear(getHead(rig).position, {1.0F, 1.6F, 0.0F});
    expectNear(getHead(rig).orientation.rotate(math::Vec3::forward()), math::Vec3::forward());
}

// A rig needs a frame of the session before it knows where the head is.
TEST_F(RigTest, RefusesToSteerBeforeTheSessionDrewAFrame) {
    fixture.engine().getClient<RuntimesClient>().add(runtime.getClient(), test::Owners::make(fixture.engine()));
    runtime.grant(Session::Mode::ImmersiveVr);
    // clang-format off
    fixture.engine().getService<Xr>().requestSession({.mode = Session::Mode::ImmersiveVr}, {}, [this](Xr::Opening opening) {
        session = std::move(opening.session);
    });
    // clang-format on
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Focused);
    ASSERT_NE(session, nullptr);

    Rig rig;
    EXPECT_FALSE(rig.getViewerPose(*session).has_value());
    EXPECT_THROW(rig.turn(*session, 1.0F), std::logic_error);
}

} // namespace haylen::xr
