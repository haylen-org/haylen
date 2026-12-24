#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "RulerPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/SessionsClient.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::xr {

// Plugins of every language measure the room of a session of augmented reality through `haylen.xr.Sessions`, such as the ruler that a plugin of C lays on the floor.
class XrRoomServiceTest : public ::testing::Test {
  protected:
    // Opens a session as an app does, on a runtime that sees a floor, a light and the depth of the room through its camera.
    void SetUp() override {
        runtime.grant(Session::Mode::ImmersiveAr);
        runtime.findsSurfaces = true;
        runtime.track = [this](const TrackingClient& tracking) { publish(tracking); };
        app.engine().getClient<RuntimesClient>().add(runtime.getClient(), test::Owners::make(app.engine()));
        app.engine().getService<Xr>().requestSession({.mode = Session::Mode::ImmersiveAr}, {}, [this](const Xr::Opening& opening) { session = opening.session; });
        ASSERT_NE(runtime.getSession(), nullptr);
        runtime.getSession()->report(Session::State::Focused);
        ASSERT_NE(session, nullptr);
        app.frames(1);
    }

    void publish(const TrackingClient& tracking) const {
        const Session::Pose floor{.position = math::Vec3{0.0F, -1.4F, -1.0F}, .orientation = math::Quat::identity()};
        const std::vector<HaylenVec2> outline{{.x = -1.0F, .y = -1.0F}, {.x = 1.0F, .y = -1.0F}, {.x = 0.0F, .y = 1.0F}};
        const std::vector<std::byte> pixels(8, std::byte{0x80});
        const std::vector<std::uint16_t> millimeters{1500, 0, 2000, 250};
        const std::vector<HaylenVec3> harmonics(9, HaylenVec3{.x = 0.5F, .y = 0.5F, .z = 0.5F});
        const std::vector<HaylenXrTrackingHit> hits{TrackingClient::Hit::toC({.pose = floor, .distance = 1.72F, .kind = SessionClient::HitKind::Plane, .plane = 5})};
        tracking.setPlane({.id = 5, .pose = floor, .alignment = TrackingClient::PlaneAlignment::Horizontal, .label = "floor"}, outline);
        tracking.setCameraPixels({.view = 0, .u = math::Vec3{1.0F, 0.0F, 0.0F}, .v = math::Vec3{0.0F, 1.0F, 0.0F}}, {.pixels = pixels, .width = 2, .height = 1, .stride = 8});
        tracking.setLight({.ambientIntensity = 400.0F, .ambientColor = math::Color::white(), .mainIntensity = 20000.0F, .mainColor = math::Color::white(), .mainDirection = math::Vec3{0.0F, -1.0F, 0.0F}}, harmonics);
        tracking.setDepth({.view = 0, .pixels = std::as_bytes(std::span(millimeters)), .width = 2, .height = 2, .stride = 4, .unit = TrackingClient::DepthUnit::Millimeters, .u = math::Vec3{1.0F, 0.0F, 0.0F}, .v = math::Vec3{0.0F, 1.0F, 0.0F}});
        for (const auto& [number, cast] : runtime.getSession()->getHitTests()) {
            tracking.setHits(number, hits);
        }
    }

    [[nodiscard]] const TestRulerTable& getRuler() const {
        return *static_cast<const TestRulerTable*>(ruler.table);
    }

    [[nodiscard]] const TestRulerReading& getReading() const {
        return *getRuler().getReading(ruler.self);
    }

    static void keepText(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    static void keepHandle(void* user, const void* item) {
        *static_cast<HaylenHandle*>(user) = static_cast<const HaylenXrSessionsInfo*>(item)->session;
    }

    static void takeAnchorAway(void* user, const void* item) {
        auto* test = static_cast<XrRoomServiceTest*>(user);
        test->app.engine().getClient<SessionsClient>().removeAnchor(test->handle, static_cast<const HaylenXrSessionsAnchor*>(item)->anchor.id);
    }

    test::TestXrRuntime runtime;
    std::shared_ptr<Session> session;
    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-ruler", .entry = &haylen_plugin_c_ruler}}}};
    HaylenObject ruler = app.engine().findObject(core::Names::intern(TEST_RULER_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keepText};
    HaylenHandle handle = 0;
};

TEST_F(XrRoomServiceTest, APluginMeasuresTheFloorAndAnchorsWhatItMet) {
    ASSERT_EQ(getRuler().aim(ruler.self, &failure), HAYLEN_RESULT_OK) << message;
    app.frames(1);
    ASSERT_EQ(getRuler().measure(ruler.self, &failure), HAYLEN_RESULT_OK) << message;
    const TestRulerReading& reading = getReading();
    EXPECT_EQ(reading.hits, 1U);
    EXPECT_FLOAT_EQ(reading.distance, 1.72F);
    EXPECT_EQ(reading.plane, session->getPlanes().front().id);
    EXPECT_FLOAT_EQ(reading.depth, 2.0F);
    EXPECT_FLOAT_EQ(reading.lux, 20000.0F);
    EXPECT_EQ(reading.harmonics, 9U);
    EXPECT_EQ(reading.cameraWidth, 2U);
    EXPECT_EQ(reading.textureWidth, 2U);
    ASSERT_EQ(session->getAnchors().size(), 1U);
    EXPECT_EQ(session->getAnchors().front()->getId(), reading.anchor);
    EXPECT_FLOAT_EQ(session->getAnchors().front()->getLocation().pose.position.y, -1.4F);

    ASSERT_EQ(getRuler().putAway(ruler.self, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_TRUE(session->getAnchors().empty());
    EXPECT_TRUE(session->getHitTests().empty());
    EXPECT_EQ(getRuler().measure(ruler.self, &failure), HAYLEN_RESULT_STALE);
}

TEST_F(XrRoomServiceTest, APluginTakesEachAnchorAwayAsItHearsOfIt) {
    const SessionsClient sessions = app.engine().getClient<SessionsClient>();
    sessions.list({.write = &keepHandle, .user = &handle});
    for (int index = 0; index < 3; ++index) {
        static_cast<void>(session->addAnchor({.position = math::Vec3{static_cast<float>(index), 0.0F, 0.0F}, .orientation = math::Quat::identity()}, {}));
    }

    sessions.listAnchors(handle, {.write = &takeAnchorAway, .user = this});
    EXPECT_TRUE(session->getAnchors().empty());
}

TEST_F(XrRoomServiceTest, ReadsEveryDistanceOfTheDepthInOneCall) {
    const SessionsClient sessions = app.engine().getClient<SessionsClient>();
    sessions.list({.write = &keepHandle, .user = &handle});
    const core::FloatBuffer meters(4, 0.0F);
    sessions.readDepth(handle, 0, meters.getView().handle());
    EXPECT_FLOAT_EQ(meters.get(0), 1.5F);
    EXPECT_FLOAT_EQ(meters.get(1), 0.0F);
    EXPECT_FLOAT_EQ(meters.get(3), 0.25F);
}

} // namespace haylen::xr
