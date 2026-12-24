#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "PortalPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/xr/ExtensionsClient.hpp"
#include "haylen/xr/Hand.hpp"
#include "haylen/xr/RuntimeClient.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/SessionClient.hpp"
#include "haylen/xr/SessionsClient.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestXrExtension.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::xr {

// Plugins of every language open sessions of XR through `haylen.xr.Sessions`, such as the portal that a plugin of C takes the player into a headset with.
class XrSessionsServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        app.engine().getClient<RuntimesClient>().add(runtime.getClient(), test::Owners::make(app.engine()));
    }

    [[nodiscard]] const TestPortalTable& getPortal() const {
        return *static_cast<const TestPortalTable*>(portal.table);
    }

    [[nodiscard]] const TestPortalState& getKnown() const {
        return *getPortal().getState(portal.self);
    }

    [[nodiscard]] std::string getSentence() const {
        return static_cast<const char*>(getKnown().sentence);
    }

    static void keepText(void* user, HaylenString told, HaylenString) {
        static_cast<std::string*>(user)->assign(told.data, told.size);
    }

    static void keepHandle(void* user, const void* item) {
        static_cast<std::vector<HaylenHandle>*>(user)->push_back(static_cast<const HaylenXrSessionsInfo*>(item)->session);
    }

    [[nodiscard]] std::vector<HaylenHandle> listSessions() const {
        std::vector<HaylenHandle> handles;
        sessions.list({.write = &keepHandle, .user = &handles});
        return handles;
    }

    // Opens the portal and brings its session to the person, as the system of a headset does.
    void enter() {
        runtime.grant(Session::Mode::ImmersiveVr);
        ASSERT_EQ(getPortal().enter(portal.self, &failure), HAYLEN_RESULT_OK) << message;
        ASSERT_NE(runtime.getSession(), nullptr);
        runtime.getSession()->report(Session::State::Ready);
        runtime.getSession()->report(Session::State::Focused);
        app.frames(1);
    }

    test::TestXrRuntime runtime;
    test::TestXrExtension extension;
    test::EngineFixture app{{}, nullptr, {.appPlugins = {{.id = "c-portal", .entry = &haylen_plugin_c_portal}}}};
    SessionsClient sessions = app.engine().getClient<SessionsClient>();
    HaylenObject portal = app.engine().findObject(core::Names::intern(TEST_PORTAL_SERVICE));
    std::string message;
    HaylenError failure{.user = &message, .write = &keepText};
};

TEST_F(XrSessionsServiceTest, APluginOpensASessionFollowsTheHeadAndEndsIt) {
    enter();
    const HaylenHandle session = getKnown().session;
    ASSERT_NE(session, 0U);
    ASSERT_TRUE(runtime.request.has_value());
    EXPECT_EQ(runtime.request->space, Session::Space::LocalFloor);
    EXPECT_EQ(runtime.request->optional, std::vector<std::string>{"handTracking"});
    EXPECT_EQ(getKnown().views, 2U);
    EXPECT_FLOAT_EQ(getKnown().head.y, 1.6F);
    EXPECT_FLOAT_EQ(sessions.getView(session, 1).pose.position.x, 1.0F + test::TestXrRuntime::kEyeOffset);
    EXPECT_EQ(sessions.getInfo(session).runtime, "test");
    EXPECT_EQ(sessions.getInfo(session).state, Session::State::Focused);
    EXPECT_EQ(listSessions(), std::vector<HaylenHandle>{session});

    // The person sees one immersive world at a time.
    EXPECT_EQ(getPortal().enter(portal.self, &failure), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(message, "An immersive session of XR is open already. Close it before you ask for another one.");

    ASSERT_EQ(getPortal().leave(portal.self, &failure), HAYLEN_RESULT_OK) << message;
    runtime.getSession()->report(Session::State::Ended);
    app.frames(1);
    EXPECT_EQ(getKnown().session, 0U);
    EXPECT_TRUE(listSessions().empty());
    EXPECT_TRUE(app.engine().getService<Xr>().getSessions().empty());
}

// The hands, the floor, a wall and an anchor that an extension publishes reach a plugin, which reads the triangles of the wall once, and looking again in every frame allocates nothing.
TEST_F(XrSessionsServiceTest, APluginSeesTheHandsAndTheRoomOfThePerson) {
    app.engine().getClient<ExtensionsClient>().add(extension.getClient(), test::Owners::make(app.engine()));
    enter();
    ASSERT_EQ(getPortal().look(portal.self, &failure), HAYLEN_RESULT_OK) << message;
    const TestPortalSight& sight = getKnown().sight;
    EXPECT_FALSE(sight.leftTracked);
    EXPECT_TRUE(sight.rightTracked);
    EXPECT_FLOAT_EQ(sight.pinch, 0.5F);
    EXPECT_EQ(sight.trackedJoints, Hand::kJoints);
    EXPECT_FLOAT_EQ(sight.fingertip.x, static_cast<float>(Hand::Joint::IndexTip) * 0.01F);
    EXPECT_FLOAT_EQ(sight.fingertip.z, -0.3F);
    EXPECT_EQ(sight.floorPoints, 4U);
    EXPECT_STREQ(static_cast<const char*>(sight.floorLabel), "floor");
    EXPECT_EQ(sight.triangles, 1U);
    EXPECT_FLOAT_EQ(sight.corner.y, 1.0F);
    EXPECT_STREQ(static_cast<const char*>(sight.anchor), "kitchen");

    const std::uint32_t reads = sight.meshReads;
    const test::AllocationTracker tracker;
    for (int look = 0; look < 3; ++look) {
        ASSERT_EQ(getPortal().look(portal.self, &failure), HAYLEN_RESULT_OK);
    }

    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_EQ(sight.meshReads, reads);
}

// Something that nobody tracks fails in words, while a feature that the runtime enabled answers as not tracked yet, and memory without enough room stays as it was.
TEST_F(XrSessionsServiceTest, TellsWhatTheSessionDoesNotTrack) {
    enter();
    EXPECT_EQ(getPortal().seeFace(portal.self, &failure), HAYLEN_RESULT_UNSUPPORTED);
    EXPECT_EQ(message, "Neither the runtime \"test\" of this session of XR nor an extension of a plugin tracks the face of the person. Name the feature \"faceTracking\" when you open the session, on a runtime that has it.");
    EXPECT_FALSE(sessions.readHands(getKnown().session, nullptr).left.tracked);

    core::FloatBuffer small(8, 7.0F);
    EXPECT_THROW(static_cast<void>(sessions.readHands(getKnown().session, small.getView().handle())), core::ContractError);
    EXPECT_FLOAT_EQ(small.get(0), 7.0F);
}

TEST_F(XrSessionsServiceTest, APluginHearsWhyTheDeviceOpensNoSession) {
    ASSERT_EQ(getPortal().ask(portal.self, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(getKnown().support, static_cast<std::uint32_t>(RuntimeClient::SupportState::Unsupported));
    EXPECT_NE(getSentence().find("The test runtime does not run this mode."), std::string::npos) << getSentence();
    ASSERT_EQ(getPortal().enter(portal.self, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(getKnown().outcome, static_cast<std::uint32_t>(SessionsClient::Outcome::Unsupported));

    runtime.deny(Session::Mode::ImmersiveVr);
    ASSERT_EQ(getPortal().enter(portal.self, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(getKnown().outcome, static_cast<std::uint32_t>(SessionsClient::Outcome::Denied));
    EXPECT_NE(getSentence().find("The person turned XR off for the app."), std::string::npos) << getSentence();
    EXPECT_EQ(getKnown().session, 0U);
}

// A session that ended leaves its handle stale, and one that only the plugin holds ends with the owner of the plugin.
TEST_F(XrSessionsServiceTest, ASessionEndsWithItsOwner) {
    const core::LifetimesClient lifetimes = app.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    HaylenHandle session = 0;
    std::function<void(const SessionsClient::Opened&)> opened = [&session](const SessionsClient::Opened& answer) { session = answer.session; };
    runtime.grant(Session::Mode::ImmersiveVr);
    sessions.open({.mode = Session::Mode::ImmersiveVr}, owner, core::ContractCallback::make(std::move(opened)));
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Ready);
    ASSERT_NE(session, 0U);
    EXPECT_EQ(sessions.getInfo(session).space, Session::Space::Local);

    lifetimes.end(owner);
    app.frames(1);
    EXPECT_TRUE(listSessions().empty());
    EXPECT_THROW(static_cast<void>(sessions.getInfo(session)), core::ContractError);
}

} // namespace haylen::xr
