#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <stdexcept>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/XrHands3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::graphics3d {

// Draws the hands of a session of the test runtime, which tracks the right hand pinching all the way with its joints 0.02 meters apart along x once a test lets it.
class XrHands3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        core::Engine& engine = fixture.engine();
        runtime.grant(xr::Session::Mode::ImmersiveVr);
        engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
        engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [this](xr::Xr::Opening opening) { session = opening.session; });
        provided = runtime.getSession();
        ASSERT_NE(provided, nullptr);
        provided->report(xr::Session::State::Focused);
        ASSERT_NE(session, nullptr);
    }

    void trackRightHand() {
        // clang-format off
        runtime.track = [](const xr::TrackingClient& tracking) {
            std::array<HaylenXrTrackingJoint, xr::Hand::kJoints> joints{};
            for (std::size_t index = 0; index < joints.size(); ++index) {
                const xr::SessionClient::Pose pose{.position = math::Vec3{static_cast<float>(index) * 0.02F, 1.0F, -0.3F}, .orientation = math::Quat::identity()};
                joints[index] = xr::TrackingClient::Joint::toC({.location = {.tracked = true, .pose = pose}, .radius = 0.01F});
            }

            tracking.setHand({.handedness = xr::SessionClient::Handedness::Right, .pinch = 1.0F}, joints);
        };
        // clang-format on
    }

    [[nodiscard]] std::size_t countVisible() const {
        const RenderWorld3D::Instances instances = world->getInstances();
        return static_cast<std::size_t>(std::ranges::count(instances.visible, std::uint8_t{1}));
    }

    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    test::TestXrRuntime::Session* provided = nullptr;
    std::shared_ptr<xr::Session> session;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    Camera3D camera;
};

// A tracked hand shows a sphere for each of its 26 joints and a cylinder for each of its 24 bones, the tips that pinch take the active color, and the hand hides once the runtime loses it or the session ends.
TEST_F(XrHands3DTest, ShowsTheJointsAndTheBonesOfATrackedHand) {
    XrHands3D hands(fixture.engine().getGraphics(), world, {});
    fixture.frames(1);
    hands.update(*session, camera);
    EXPECT_EQ(world->size(), 100U);
    EXPECT_EQ(countVisible(), 0U);

    trackRightHand();
    fixture.frames(1);
    hands.update(*session, camera);
    EXPECT_EQ(countVisible(), 50U);
    const RenderWorld3D::Instances instances = world->getInstances();
    const std::size_t thumbTip = 50 + static_cast<std::size_t>(xr::Hand::Joint::ThumbTip);
    const std::size_t wrist = 50 + static_cast<std::size_t>(xr::Hand::Joint::Wrist);
    EXPECT_EQ(instances.tints[thumbTip], hands.getOptions().activeColor);
    EXPECT_EQ(instances.tints[wrist], hands.getOptions().color);
    EXPECT_NEAR(instances.transforms[wrist].getColumn(0).getXyz().getLength(), 0.01F, 1e-6F);

    hands.setOptions({.bones = false});
    hands.update(*session, camera);
    EXPECT_EQ(countVisible(), 26U);

    runtime.track = [](const xr::TrackingClient& tracking) { tracking.removeHand(xr::SessionClient::Handedness::Right); };
    fixture.frames(1);
    hands.update(*session, camera);
    EXPECT_EQ(countVisible(), 0U);

    trackRightHand();
    fixture.frames(1);
    session->close();
    provided->report(xr::Session::State::Ended);
    hands.update(*session, camera);
    EXPECT_EQ(countVisible(), 0U);
}

TEST_F(XrHands3DTest, NeedsAWorld) {
    EXPECT_THROW(XrHands3D(fixture.engine().getGraphics(), nullptr, {}), std::invalid_argument);
}

} // namespace haylen::graphics3d
