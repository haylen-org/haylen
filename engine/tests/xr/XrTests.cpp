#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/input/ActionMap.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/DevicesClient.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemAnswer.hpp"
#include "haylen/xr/Body.hpp"
#include "haylen/xr/ExtensionsClient.hpp"
#include "haylen/xr/Face.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/ActionBindings.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestXrExtension.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::xr {

// The XR of an engine: the runtimes it asks for a mode, the sessions it opens on them with the state of each, the frame it reads before the app updates and the end of a session with its owner.
class XrTest : public ::testing::Test {
  protected:
    // Asks for a session and keeps the answer once it arrives.
    void request(core::Engine& engine, Session::Options options, const core::Lifetime& owner = {}) {
        engine.getService<Xr>().requestSession(std::move(options), owner, [this](Xr::Opening value) { opening = std::move(value); });
    }

    // Adds the runtime to the registry of the engine, under the owner of the test, as a plugin adds its runtime.
    static void add(core::Engine& engine, test::TestXrRuntime& runtime) {
        engine.getClient<RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    }

    // Keeps the states that the bus publishes for the sessions.
    [[nodiscard]] core::ScopedConnection listen(core::Engine& engine) {
        return core::ScopedConnection(engine.getEvents().on<Xr::SessionStateChanged>([this](const Xr::SessionStateChanged& changed, core::EventBus::Event&) { states.push_back(changed.state); }));
    }

    std::optional<Xr::Opening> opening;
    std::vector<Session::State> states;
};

TEST_F(XrTest, OpensAnInlineSessionWhoseOneViewFillsTheWindowAndFollowsTheApp) {
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const core::ScopedConnection heard = listen(engine);
    std::optional<platform::SystemAnswer> support;
    engine.getService<Xr>().getSupport(Session::Mode::Inline, {}, [&support](const platform::SystemAnswer& answer) { support = answer; });
    ASSERT_TRUE(support.has_value());
    EXPECT_EQ(support->state, platform::SystemAnswer::State::Granted);

    request(engine, {});
    EXPECT_FALSE(opening.has_value());
    fixture.frames(1);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    EXPECT_EQ(session->getRuntime(), "inline");
    EXPECT_EQ(session->getSpace(), Session::Space::Viewer);
    EXPECT_EQ(session->getState(), Session::State::Ready);
    EXPECT_TRUE(session->getViews().empty());

    // The session runs in the next frame, and the app reads its one view in the frame that the view belongs to.
    fixture.frames(1);
    EXPECT_EQ(session->getState(), Session::State::Focused);
    ASSERT_EQ(session->getViews().size(), 1U);
    const Session::View& view = session->getViews().front();
    const math::Vec2 framebuffer = engine.getWindow().getFramebufferSize();
    EXPECT_EQ(view.width, static_cast<std::uint32_t>(framebuffer.x));
    EXPECT_EQ(view.height, static_cast<std::uint32_t>(framebuffer.y));
    EXPECT_FLOAT_EQ(view.fov.z - view.fov.w, 1.5707963F);
    EXPECT_TRUE(session->isShown());
    EXPECT_TRUE(session->locate(Session::Space::Local).tracked);
    EXPECT_THROW(static_cast<void>(session->locate(Session::Space::Stage)), core::ContractError);
    EXPECT_TRUE(session->getFrameRates().empty());

    engine.handleEvent({.type = platform::Event::Type::FocusLost});
    fixture.frames(1);
    EXPECT_EQ(session->getState(), Session::State::Visible);

    session->close();
    fixture.frames(2);
    EXPECT_EQ(session->getState(), Session::State::Ended);
    EXPECT_TRUE(session->getViews().empty());
    EXPECT_TRUE(engine.getService<Xr>().getSessions().empty());
    EXPECT_EQ(states, (std::vector<Session::State>{Session::State::Ready, Session::State::Focused, Session::State::Visible, Session::State::Stopping, Session::State::Ended}));
}

// A mode that no runtime grants answers with the reason of every runtime, and its request with the refusal.
TEST_F(XrTest, RefusesAModeThatNoRuntimeRunsWithTheReasonOfEveryRuntime) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    add(engine, runtime);
    std::optional<platform::SystemAnswer> support;
    engine.getService<Xr>().getSupport(Session::Mode::ImmersiveAr, {}, [&support](const platform::SystemAnswer& answer) { support = answer; });
    ASSERT_TRUE(support.has_value());
    EXPECT_EQ(support->state, platform::SystemAnswer::State::Unsupported);
    EXPECT_NE(support->message.find("\"immersiveAr\""), std::string::npos);
    EXPECT_NE(support->message.find("The test runtime does not run this mode."), std::string::npos);
    EXPECT_NE(support->message.find("The runtime \"inline\" draws inside the window"), std::string::npos);

    runtime.deny(Session::Mode::ImmersiveAr);
    request(engine, {.mode = Session::Mode::ImmersiveAr});
    ASSERT_TRUE(opening.has_value());
    EXPECT_EQ(opening->session, nullptr);
    EXPECT_EQ(opening->refusal, Xr::Refusal::Denied);
    EXPECT_NE(opening->message.find("The person turned XR off for the app."), std::string::npos);
    EXPECT_FALSE(runtime.request.has_value());
}

// The runtime added last serves its modes first, with the space of an immersive session and the features that the app names.
TEST_F(XrTest, OpensTheSessionOnTheRuntimeAddedLastAndReadsItsFrameBeforeTheAppUpdates) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::Inline);
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);

    request(engine, {.mode = Session::Mode::ImmersiveVr, .space = std::nullopt, .required = {"handTracking"}, .optional = {"layers"}});
    ASSERT_TRUE(runtime.request.has_value());
    EXPECT_EQ(runtime.request->space, Session::Space::Local);
    EXPECT_EQ(runtime.request->required, (std::vector<std::string>{"handTracking"}));
    EXPECT_EQ(runtime.request->optional, (std::vector<std::string>{"layers"}));
    EXPECT_FALSE(opening.has_value());
    EXPECT_THROW(request(engine, {.mode = Session::Mode::ImmersiveAr}), std::invalid_argument);

    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Ready);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    EXPECT_EQ(session->getRuntime(), "test");

    provided->report(Session::State::Focused);
    fixture.frames(3);
    EXPECT_EQ(runtime.begins, 3);
    EXPECT_EQ(runtime.ends, 3);
    ASSERT_EQ(session->getViews().size(), 2U);
    EXPECT_FLOAT_EQ(session->getViews()[0].pose.position.x, 3.0F - test::TestXrRuntime::kEyeOffset);
    EXPECT_FLOAT_EQ(session->getViews()[1].pose.position.x, 3.0F + test::TestXrRuntime::kEyeOffset);
    EXPECT_DOUBLE_EQ(session->getDisplayTime(), 3.0 * 0.0125);
    EXPECT_EQ(session->getFrameRates(), (std::vector<float>{72.0F, 90.0F}));
    session->requestFrameRate(90.0F);
    EXPECT_FLOAT_EQ(session->getFrameRate(), 90.0F);
    EXPECT_THROW(session->requestFrameRate(60.0F), core::ContractError);
}

// An extension of a plugin asks the runtime for its features, reads the handle of the system once the session opened and publishes the hands, planes, meshes and anchors that the app reads, and what it published leaves with it.
TEST_F(XrTest, AsksTheExtensionsForTheirFeaturesAndPublishesWhatTheyTrack) {
    test::TestXrRuntime runtime;
    test::TestXrExtension extension;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveAr);
    add(engine, runtime);
    const HaylenHandle added = engine.getClient<ExtensionsClient>().add(extension.getClient(), test::Owners::make(engine));
    std::vector<Xr::PlaneChanged> planes;
    std::vector<Xr::HandChanged> hands;
    const core::ScopedConnection heardPlanes(engine.getEvents().on<Xr::PlaneChanged>([&planes](const Xr::PlaneChanged& changed, core::EventBus::Event&) { planes.push_back(changed); }));
    const core::ScopedConnection heardHands(engine.getEvents().on<Xr::HandChanged>([&hands](const Xr::HandChanged& changed, core::EventBus::Event&) { hands.push_back(changed); }));

    request(engine, {.mode = Session::Mode::ImmersiveAr, .optional = {"anchors", "handTracking"}});
    ASSERT_TRUE(runtime.request.has_value());
    EXPECT_EQ(runtime.request->required, (std::vector<std::string>{"planeDetection"}));
    EXPECT_EQ(runtime.request->optional, (std::vector<std::string>{"anchors", "handTracking"}));
    EXPECT_EQ(extension.starts, 1);
    EXPECT_EQ(extension.native, test::TestXrRuntime::kNativeSession);

    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    EXPECT_EQ(session->getFeatures().size(), 3U);
    fixture.frames(2);
    EXPECT_EQ(extension.updates, 2);
    EXPECT_FALSE(session->getHands()[0].tracked);
    ASSERT_TRUE(session->getHands()[1].tracked);
    EXPECT_FLOAT_EQ(session->getHands()[1].pinch, 0.5F);
    EXPECT_FLOAT_EQ(session->getHands()[1].getJoint(Hand::Joint::LittleTip).location.pose.position.x, 0.25F);
    ASSERT_EQ(session->getPlanes().size(), 1U);
    EXPECT_EQ(session->getPlanes()[0].label, "floor");
    EXPECT_EQ(session->getPlanes()[0].polygon.size(), 4U);
    ASSERT_EQ(session->getSceneMeshes().size(), 1U);
    EXPECT_EQ(session->getSceneMeshes()[0].revision, 2U);
    ASSERT_EQ(session->getAnchors().size(), 1U);
    EXPECT_EQ(session->getAnchors()[0]->getPersistentId(), "kitchen");
    EXPECT_FALSE(session->getAnchors()[0]->isAddedByApp());
    EXPECT_THROW(session->getAnchors()[0]->remove(), std::logic_error);
    ASSERT_EQ(planes.size(), 1U);
    EXPECT_EQ(planes[0].change, Session::Change::Added);
    ASSERT_EQ(hands.size(), 1U);
    EXPECT_EQ(hands[0].handedness, Session::Handedness::Right);
    EXPECT_TRUE(hands[0].tracked);

    engine.getClient<ExtensionsClient>().remove(added);
    EXPECT_EQ(extension.stops, 1);
    EXPECT_FALSE(session->getHands()[1].tracked);
    EXPECT_TRUE(session->getPlanes().empty());
    EXPECT_TRUE(session->getSceneMeshes().empty());
    EXPECT_TRUE(session->getAnchors().empty());
    fixture.frames(1);
    EXPECT_EQ(extension.updates, 2);
    ASSERT_EQ(planes.size(), 2U);
    EXPECT_EQ(planes[1].change, Session::Change::Removed);
    ASSERT_EQ(hands.size(), 2U);
    EXPECT_FALSE(hands[1].tracked);
}

// A runtime publishes the body and the face of the person, whose joints and expressions the app reads by name, each with one event as it finds or loses it, and refuses what its contract does not hold.
TEST_F(XrTest, PublishesTheBodyAndTheFaceThatARuntimeTracks) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    std::vector<bool> bodies;
    std::vector<bool> faces;
    const core::ScopedConnection heardBodies(engine.getEvents().on<Xr::BodyChanged>([&bodies](const Xr::BodyChanged& changed, core::EventBus::Event&) { bodies.push_back(changed.tracked); }));
    const core::ScopedConnection heardFaces(engine.getEvents().on<Xr::FaceChanged>([&faces](const Xr::FaceChanged& changed, core::EventBus::Event&) { faces.push_back(changed.tracked); }));

    runtime.grant(Session::Mode::ImmersiveVr);
    std::vector<HaylenXrTrackingBodyJoint> joints(Body::kJoints, TrackingClient::BodyJoint::toC({}));
    joints[static_cast<std::size_t>(Body::Joint::LeftHand)] = TrackingClient::BodyJoint::toC({.location = {.tracked = true, .pose = {.position = math::Vec3{-0.7F, 1.4F, 0.0F}, .orientation = math::Quat::identity()}}, .confidence = 0.75F});
    std::vector<float> weights(Face::kExpressions, 0.0F);
    weights[static_cast<std::size_t>(Face::Expression::JawOpen)] = 0.5F;
    std::size_t refused = 0;
    // clang-format off
    runtime.track = [&](const TrackingClient& tracking) {
        tracking.setBody(joints);
        tracking.setFace({.upperConfidence = 1.0F, .lowerConfidence = 0.25F}, weights);
        try {
            tracking.setBody(std::span(joints).first(3));
        } catch (const core::ContractError&) {
            ++refused;
        }

        const std::vector<float> beyond(Face::kExpressions, 1.5F);
        try {
            tracking.setFace({.upperConfidence = 1.0F, .lowerConfidence = 1.0F}, beyond);
        } catch (const core::ContractError&) {
            ++refused;
        }
    };
    // clang-format on
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    EXPECT_FALSE(session->getBody().tracked);
    EXPECT_FALSE(session->getFace().tracked);

    fixture.frames(2);
    EXPECT_EQ(refused, 4U);
    ASSERT_TRUE(session->getBody().tracked);
    EXPECT_FALSE(session->getBody().getJoint(Body::Joint::Hips).location.tracked);
    EXPECT_FLOAT_EQ(session->getBody().getJoint(Body::Joint::LeftHand).location.pose.position.x, -0.7F);
    EXPECT_FLOAT_EQ(session->getBody().getJoint(Body::Joint::LeftHand).confidence, 0.75F);
    ASSERT_TRUE(session->getFace().tracked);
    EXPECT_FLOAT_EQ(session->getFace().getWeight(Face::Expression::JawOpen), 0.5F);
    EXPECT_FLOAT_EQ(session->getFace().getConfidence(Face::Expression::JawOpen), 0.25F);
    EXPECT_FLOAT_EQ(session->getFace().getConfidence(Face::Expression::EyeBlinkLeft), 1.0F);
    EXPECT_EQ(bodies, std::vector<bool>{true});
    EXPECT_EQ(faces, std::vector<bool>{true});

    // clang-format off
    runtime.track = [](const TrackingClient& tracking) {
        tracking.removeBody();
        tracking.removeFace();
    };
    // clang-format on
    fixture.frames(2);
    EXPECT_FALSE(session->getBody().tracked);
    EXPECT_FALSE(session->getFace().tracked);
    EXPECT_EQ(bodies, (std::vector<bool>{true, false}));
    EXPECT_EQ(faces, (std::vector<bool>{true, false}));
}

// An extension that fails a frame leaves the session with what it published, and the app sees its failure as an error of the engine.
TEST_F(XrTest, TakesOutAnExtensionThatFailsAFrameAndReportsWhy) {
    test::TestXrRuntime runtime;
    test::TestXrExtension extension;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    engine.getClient<ExtensionsClient>().add(extension.getClient(), test::Owners::make(engine));
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    fixture.frames(1);
    ASSERT_EQ(opening->session->getPlanes().size(), 1U);

    extension.failure = "The camera of the headset is off.";
    fixture.frames(1);
    EXPECT_EQ(extension.stops, 1);
    EXPECT_TRUE(opening->session->getPlanes().empty());
    const core::AppError* error = engine.getError();
    ASSERT_NE(error, nullptr);
    EXPECT_NE(error->getMessage().find("The extension \"test\" of XR failed a frame"), std::string::npos);
    EXPECT_NE(error->getMessage().find("The camera of the headset is off."), std::string::npos);
}

// The anchors of the app follow the runtime where it tracks anchors and stay where the app put them elsewhere, and the device mixes the views with the world in the mode that the app picks of those it offers.
TEST_F(XrTest, KeepsTheAnchorsOfTheAppAndTheBlendModeOfTheDevice) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveAr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveAr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    EXPECT_EQ(session->getBlendModes().size(), 3U);
    session->setBlendMode(Session::BlendMode::AlphaBlend);
    EXPECT_EQ(session->getBlendMode(), Session::BlendMode::AlphaBlend);
    fixture.frames(1);

    const Session::Pose pose{.position = math::Vec3{0.0F, 1.0F, -2.0F}, .orientation = math::Quat::identity()};
    const std::shared_ptr<Anchor> kept = session->addAnchor(pose, {});
    runtime.tracksAnchors = true;
    core::LifetimeSource holder;
    const std::shared_ptr<Anchor> followed = session->addAnchor(pose, holder.getLifetime());
    EXPECT_TRUE(kept->isAddedByApp());
    EXPECT_NE(kept->getId(), followed->getId());
    ASSERT_EQ(provided->getAnchors().size(), 1U);
    fixture.frames(1);
    EXPECT_FLOAT_EQ(kept->getLocation().pose.position.y, 1.0F);
    EXPECT_FLOAT_EQ(followed->getLocation().pose.position.y, 1.01F);
    EXPECT_EQ(session->getAnchors().size(), 2U);

    kept->remove();
    EXPECT_TRUE(kept->isRemoved());
    EXPECT_EQ(provided->getAnchors().size(), 1U);
    const std::shared_ptr<Anchor> owned = followed;
    holder.end();
    fixture.frames(1);
    EXPECT_TRUE(owned->isRemoved());
    EXPECT_TRUE(provided->getAnchors().empty());
    EXPECT_TRUE(session->getAnchors().empty());
}

// A runtime of augmented reality publishes the image of its camera, the light around the person and the depth of the room, and casts the hit tests of the app onto the planes that it tracks.
TEST_F(XrTest, SeesTheWorldThroughTheCameraOfAPhoneWithItsLightDepthAndHits) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveAr);
    const std::vector<std::byte> pixels(8, std::byte{0x80});
    const std::vector<std::uint16_t> millimeters{1500, 0, 2000, 250};
    const std::vector<HaylenVec3> harmonics(9, HaylenVec3{.x = 0.5F, .y = 0.5F, .z = 0.5F});
    const Session::Pose floor{.position = math::Vec3{0.0F, -1.4F, -1.0F}, .orientation = math::Quat::identity()};
    const std::vector<HaylenVec2> outline{{.x = -1.0F, .y = -1.0F}, {.x = 1.0F, .y = -1.0F}, {.x = 0.0F, .y = 1.0F}};
    // clang-format off
    runtime.track = [&](const TrackingClient& tracking) {
        tracking.setPlane({.id = 5, .pose = floor, .alignment = TrackingClient::PlaneAlignment::Horizontal, .label = "floor"}, outline);
        tracking.setCameraPixels({.view = 0, .u = math::Vec3{0.0F, 1.0F, 0.0F}, .v = math::Vec3{1.0F, 0.0F, 0.0F}}, {.pixels = pixels, .width = 2, .height = 1, .stride = 8});
        tracking.setLight({.ambientIntensity = 400.0F, .ambientColor = math::Color::white(), .mainIntensity = 20000.0F, .mainColor = math::Color::white(), .mainDirection = math::Vec3{0.0F, -2.0F, 0.0F}}, harmonics);
        tracking.setDepth({.view = 0, .pixels = std::as_bytes(std::span(millimeters)), .width = 2, .height = 2, .stride = 4, .unit = TrackingClient::DepthUnit::Millimeters, .u = math::Vec3{1.0F, 0.0F, 0.0F}, .v = math::Vec3{0.0F, 1.0F, 0.0F}});
        const std::vector<HaylenXrTrackingHit> hits{TrackingClient::Hit::toC({.pose = floor, .distance = 1.72F, .kind = SessionClient::HitKind::Plane, .plane = 5})};
        for (const auto& [number, cast] : runtime.getSession()->getHitTests()) {
            tracking.setHits(number, hits);
        }
    };
    // clang-format on
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveAr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    const HitTest::Options ray{.space = Session::Space::Viewer, .origin = math::Vec3{}, .direction = math::Vec3{0.0F, 0.0F, -1.0F}, .kinds = 1U << static_cast<std::uint32_t>(HitTest::Kind::Plane)};
    EXPECT_THROW(static_cast<void>(session->addHitTest(ray, {})), core::ContractError);
    fixture.frames(1);

    ASSERT_EQ(session->getCameras().size(), 1U);
    EXPECT_EQ(session->getCameras().front().texture->getWidth(), 2);
    EXPECT_FLOAT_EQ(session->getCameras().front().u.y, 1.0F);
    ASSERT_TRUE(session->getLight().has_value());
    EXPECT_FLOAT_EQ(session->getLight()->mainDirection.y, -1.0F);
    ASSERT_TRUE(session->getLight()->harmonics.has_value());
    ASSERT_EQ(session->getDepths().size(), 1U);
    EXPECT_FLOAT_EQ(session->getDepths().front().meters[0], 1.5F);
    EXPECT_FLOAT_EQ(session->getDepths().front().meters[1], 0.0F);
    EXPECT_FLOAT_EQ(session->getDepths().front().getDistance({0.25F, 0.75F}), 2.0F);
    EXPECT_FLOAT_EQ(session->getDepths().front().getDistance({1.5F, 0.25F}), 0.0F);

    runtime.findsSurfaces = true;
    EXPECT_THROW(static_cast<void>(session->addHitTest({.space = Session::Space::Viewer, .direction = math::Vec3{}, .kinds = 1}, {})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(session->addHitTest({.space = Session::Space::Viewer, .direction = math::Vec3{0.0F, 0.0F, -1.0F}, .kinds = 0}, {})), std::invalid_argument);
    core::LifetimeSource holder;
    const std::shared_ptr<HitTest> test = session->addHitTest(ray, holder.getLifetime());
    ASSERT_EQ(provided->getHitTests().size(), 1U);
    EXPECT_TRUE(test->getHits().empty());
    fixture.frames(1);
    ASSERT_EQ(test->getHits().size(), 1U);
    ASSERT_EQ(session->getPlanes().size(), 1U);
    EXPECT_EQ(test->getHits().front().plane, session->getPlanes().front().id);
    EXPECT_FLOAT_EQ(test->getHits().front().distance, 1.72F);

    holder.end();
    fixture.frames(1);
    EXPECT_TRUE(test->isRemoved());
    EXPECT_TRUE(test->getHits().empty());
    EXPECT_TRUE(provided->getHitTests().empty());
}

// The app lowers the size of the views and sets their foveation through the runtime, and the frames that show late count the periods of the frame rate that they missed, without the time in which the session did not run.
TEST_F(XrTest, ScalesTheViewsAndCountsTheFramesThatShowLate) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    const std::shared_ptr<Session> session = opening->session;
    ASSERT_NE(session, nullptr);

    session->requestViewScale(0.5F);
    session->setFoveation(0.75F);
    EXPECT_THROW(session->requestViewScale(0.0F), core::ContractError);
    EXPECT_THROW(session->setFoveation(1.5F), core::ContractError);
    fixture.frames(2);
    ASSERT_EQ(session->getViews().size(), 2U);
    EXPECT_FLOAT_EQ(session->getViews()[0].scale, 0.5F);
    EXPECT_FLOAT_EQ(session->getFoveation(), 0.75F);
    EXPECT_EQ(session->getFrameStats().frames, 2U);
    EXPECT_EQ(session->getFrameStats().missedFrames, 0U);
    EXPECT_NEAR(session->getFrameStats().frameSeconds, 0.0125, 1e-9);

    runtime.missed = 3;
    fixture.frames(1);
    EXPECT_EQ(session->getFrameStats().frames, 3U);
    EXPECT_EQ(session->getFrameStats().missedFrames, 3U);
    EXPECT_NEAR(session->getFrameStats().frameSeconds, 0.05, 1e-9);

    provided->report(Session::State::Idle);
    runtime.missed = 1000;
    provided->report(Session::State::Focused);
    fixture.frames(2);
    EXPECT_EQ(session->getFrameStats().frames, 5U);
    EXPECT_EQ(session->getFrameStats().missedFrames, 3U);
}

// Each source of input is an input device of its hand that the action map reads in the frame the runtime reports it, which keeps its profile while it stays, rumbles through the motor of the source and leaves with the source, and a session without sources adds no device.
TEST_F(XrTest, ReadsTheSourcesOfInputAsDevicesOfTheirHands) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const input::Input& input = engine.getService<input::Input>();
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    const std::shared_ptr<Session> session = opening->session;
    ASSERT_NE(session, nullptr);

    fixture.frames(1);
    EXPECT_TRUE(session->getInputSources().empty());
    EXPECT_TRUE(input.getDevices().empty());
    EXPECT_FALSE(input.findControl("<xrRightHand>/trigger"));

    const SessionClient::Location held{.tracked = true, .pose = {.position = {0.2F, 1.1F, -0.3F}, .orientation = math::Quat::identity()}};
    SessionClient::InputSource right{.id = 7, .handedness = Session::Handedness::Right, .targetRayMode = Session::TargetRayMode::TrackedPointer, .aim = held, .hasGrip = true, .grip = held, .trigger = 0.75F, .thumbstick = {0.5F, -1.0F}, .buttons = Session::kTrigger | Session::kPrimary, .touches = Session::kThumbstick};
    const SessionClient::InputSource gaze{.id = 9, .handedness = Session::Handedness::None, .targetRayMode = Session::TargetRayMode::Gaze, .aim = held};
    runtime.inputs = {{.state = right, .profile = "oculus-touch-v3"}, {.state = gaze, .profile = ""}};
    fixture.frames(1);
    ASSERT_EQ(session->getInputSources().size(), 2U);
    const Session::InputSource& source = session->getInputSources()[0];
    EXPECT_EQ(source.profile, "oculus-touch-v3");
    EXPECT_TRUE(source.state.hasGrip);
    EXPECT_FLOAT_EQ(source.state.grip.pose.position.y, 1.1F);
    const input::DeviceState* device = input.findDevice(source.device);
    ASSERT_NE(device, nullptr);
    EXPECT_EQ(device->layout, "xrRightHand");
    EXPECT_EQ(device->name, "oculus-touch-v3");
    ASSERT_EQ(input.getDevices().size(), 2U);
    EXPECT_EQ(input.getDevices()[1].layout, "xrPointer");
    const std::optional<input::Input::ControlValue> trigger = input.findControl("<xrRightHand>/trigger");
    ASSERT_TRUE(trigger.has_value());
    EXPECT_FLOAT_EQ(trigger->value.x, 0.75F);
    const std::optional<input::Input::ControlValue> stick = input.findControl("<xrRightHand>/thumbstick");
    ASSERT_TRUE(stick.has_value());
    EXPECT_FLOAT_EQ(stick->value.y, 1.0F);
    EXPECT_TRUE(input.isControlPressed("<xrRightHand>/primary"));
    EXPECT_TRUE(input.isControlDown("<xrRightHand>/thumbstickTouch"));
    EXPECT_FALSE(input.isControlDown("<xrRightHand>/secondary"));
    EXPECT_FALSE(input.findControl("<xrLeftHand>/trigger"));

    const HaylenHandle kept = source.device;
    engine.getClient<input::DevicesClient>().rumble(kept, {.low = 0.25F, .high = 0.5F, .duration = 0.1F});
    ASSERT_EQ(runtime.pulses.size(), 1U);
    EXPECT_EQ(runtime.pulses[0].input, 7U);
    EXPECT_FLOAT_EQ(runtime.pulses[0].strength, 0.5F);

    right.buttons = 0;
    runtime.inputs = {{.state = right, .profile = "oculus-touch-v3"}};
    fixture.frames(1);
    ASSERT_EQ(session->getInputSources().size(), 1U);
    EXPECT_EQ(session->getInputSources()[0].device, kept);
    EXPECT_TRUE(input.isControlReleased("<xrRightHand>/primary"));
    ASSERT_EQ(input.getDevices().size(), 1U);

    session->close();
    provided->report(Session::State::Ended);
    EXPECT_TRUE(session->getInputSources().empty());
    fixture.frames(1);
    EXPECT_TRUE(input.getDevices().empty());
}

// The actions of the default action map whose bindings to the hands are controls that fit their type, without modifiers, reach the request of the session, while an action with a control of another kind or a binding of one direction keeps reading the controls of the hands. The runtime then answers those actions in place of their bindings to the hands until the session ends, while their keys still read.
TEST_F(XrTest, LetsTheRuntimeReadTheActionsOfTheAppThatBindTheHands) {
    using Action = input::ActionMap::Action;
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    input::ActionMap& map = *engine.getService<input::ActionMaps>().getDefault();
    map.define({.name = "grab", .type = Action::Type::Button, .bindings = {test::ActionBindings::parse("<xrRightHand>/squeeze"), test::ActionBindings::parse("<xrLeftHand>/squeeze"), test::ActionBindings::parse("key:g")}});
    map.define({.name = "move", .type = Action::Type::Vector, .bindings = {test::ActionBindings::parse("<xrLeftHand>/thumbstick")}});
    map.define({.name = "aim", .type = Action::Type::Button, .bindings = {test::ActionBindings::parse("<xrRightHand>/thumbstick")}});
    map.define({.name = "throttle", .type = Action::Type::Axis, .positive = {test::ActionBindings::parse("<xrRightHand>/trigger")}});
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    ASSERT_TRUE(runtime.request.has_value());
    const std::vector<test::TestXrRuntime::ActionBinding>& named = runtime.request->actions;
    ASSERT_EQ(named.size(), 3U);
    EXPECT_EQ(named[0].action, "grab");
    EXPECT_EQ(named[0].handedness, Session::Handedness::Right);
    EXPECT_EQ(named[0].control, "squeeze");
    EXPECT_EQ(named[1].handedness, Session::Handedness::Left);
    EXPECT_EQ(named[2].action, "move");
    EXPECT_EQ(named[2].type, RuntimeClient::ActionType::Vector);
    EXPECT_EQ(named[2].control, "thumbstick");

    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    const std::shared_ptr<Session> session = opening->session;
    ASSERT_NE(session, nullptr);
    runtime.actions = {{"grab", {.value = 1.0F}}, {"move", {.vector = {0.0F, 1.0F}}}};
    fixture.frames(1);
    EXPECT_TRUE(map.isDown("grab"));
    EXPECT_FLOAT_EQ(map.getVector("move").y, -1.0F) << "The stick that the runtime reports forward points up, as the stick of a gamepad does.";

    const SessionClient::Location held{.tracked = true, .pose = {.position = {0.2F, 1.1F, -0.3F}, .orientation = math::Quat::identity()}};
    const SessionClient::InputSource right{.id = 7, .handedness = Session::Handedness::Right, .targetRayMode = Session::TargetRayMode::TrackedPointer, .aim = held, .hasGrip = true, .grip = held, .squeeze = 1.0F, .buttons = Session::kSqueeze};
    runtime.inputs = {{.state = right, .profile = "oculus-touch-v3"}};
    runtime.actions = {{"grab", {}}, {"move", {}}};
    fixture.frames(1);
    EXPECT_FALSE(map.isDown("grab"));
    EXPECT_FLOAT_EQ(map.getVector("move").y, 0.0F);
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::G});
    fixture.frames(1);
    EXPECT_TRUE(map.isDown("grab"));
    engine.handleEvent({.type = platform::Event::Type::KeyUp, .key = input::Key::G});

    session->close();
    provided->report(Session::State::Ended);
    fixture.frames(1);
    EXPECT_EQ(engine.getService<input::Input>().getActionSources().find("grab"), nullptr);
}

// The bounds of the area arrive when the runtime reports them, measure how far a point lies inside them through the space `stage`, and tell the bus when the head of the person, which moves one meter along x in each frame of the test runtime, first stands inside them and when it leaves them, but nothing while the runtime does not know where the room is.
TEST_F(XrTest, MeasuresTheBoundsOfTheAreaAndTellsWhenTheHeadCrossesThem) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    std::vector<float> areas;
    std::vector<bool> crossings;
    // clang-format off
    const core::ScopedConnection changed(engine.getEvents().on<Xr::BoundsChanged>([&areas](const Xr::BoundsChanged& event, core::EventBus::Event&) {
        areas.push_back(event.area);
    }));
    const core::ScopedConnection crossed(engine.getEvents().on<Xr::BoundsCrossed>([&crossings](const Xr::BoundsCrossed& event, core::EventBus::Event&) {
        crossings.push_back(event.inside);
    }));
    // clang-format on
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    const std::shared_ptr<Session> session = opening->session;
    ASSERT_NE(session, nullptr);
    EXPECT_TRUE(session->getBounds().empty());
    EXPECT_FALSE(session->getViewerPose().has_value());

    runtime.bounds = {{-0.5F, -1.0F}, {2.5F, -1.0F}, {2.5F, 1.0F}, {-0.5F, 1.0F}};
    provided->reportBounds();
    EXPECT_EQ(session->getState(), Session::State::Focused);
    ASSERT_EQ(session->getBounds().size(), 4U);
    EXPECT_EQ(areas, std::vector<float>{6.0F});

    fixture.frames(1);
    const std::optional<Session::Pose> viewer = session->getViewerPose();
    ASSERT_TRUE(viewer.has_value());
    EXPECT_FLOAT_EQ(viewer->position.x, 1.0F);
    EXPECT_FLOAT_EQ(viewer->position.y, 1.6F);
    EXPECT_FLOAT_EQ(session->getBoundsDistance(viewer->position), 1.0F);
    EXPECT_FLOAT_EQ(session->getBoundsDistance({4.0F, 1.6F, 0.0F}), -1.5F);
    EXPECT_EQ(crossings, std::vector<bool>{true});

    runtime.knowsRoom = false;
    fixture.frames(1);
    EXPECT_EQ(crossings, std::vector<bool>{true});

    runtime.knowsRoom = true;
    fixture.frames(1);
    EXPECT_EQ(crossings, (std::vector<bool>{true, false}));

    runtime.bounds.clear();
    provided->reportBounds();
    EXPECT_EQ(areas, (std::vector<float>{6.0F, 0.0F}));
    EXPECT_THROW(static_cast<void>(session->getBoundsDistance({})), std::logic_error);
}

// A session whose owner ended lets its runtime go in the next frame, and nothing of it stays with the engine.
TEST_F(XrTest, SimulatesAHeadsetThatTheKeyboardAndTheMouseDriveInDevelopment) {
    test::EngineFixture fixture({}, nullptr, {.development = true});
    core::Engine& engine = fixture.engine();
    request(engine, {.mode = Session::Mode::ImmersiveVr, .space = Session::Space::LocalFloor});
    fixture.frames(2);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    const std::shared_ptr<Session> session = opening->session;
    EXPECT_EQ(session->getRuntime(), "simulator");
    EXPECT_EQ(session->getState(), Session::State::Focused);

    // The eyes stand side by side at the height of the eyes over the floor, each in its half of the window, inside bounds of 4 by 3 meters, with a controller in each hand.
    ASSERT_EQ(session->getViews().size(), 2U);
    EXPECT_NEAR(session->getViews()[0].pose.position.x, -0.032F, 1e-5F);
    EXPECT_NEAR(session->getViews()[1].pose.position.y, 1.6F, 1e-5F);
    ASSERT_EQ(session->getTargets().size(), 2U);
    EXPECT_FLOAT_EQ(session->getTargets()[1].viewport.x, std::floor(engine.getWindow().getFramebufferSize().x * 0.5F));
    EXPECT_EQ(session->getBounds().size(), 4U);
    EXPECT_NEAR(session->getBoundsDistance({0.0F, 1.6F, 0.0F}), 1.5F, 1e-5F);
    ASSERT_EQ(session->getInputSources().size(), 2U);
    EXPECT_EQ(session->getInputSources()[1].profile, "generic-trigger-squeeze-thumbstick");

    // The right mouse button lets the mouse turn the head and the key W walk where it looks, and the left button pulls the trigger of the right controller.
    engine.handleEvent({.type = platform::Event::Type::MouseDown, .mouseButton = input::MouseButton::Right});
    engine.handleEvent({.type = platform::Event::Type::MouseMove, .delta = {100.0F, 0.0F}});
    engine.handleEvent({.type = platform::Event::Type::KeyDown, .key = input::Key::W});
    engine.handleEvent({.type = platform::Event::Type::MouseDown, .mouseButton = input::MouseButton::Left});
    fixture.frames(3);
    const std::optional<Session::Pose> viewer = session->getViewerPose();
    ASSERT_TRUE(viewer.has_value());
    EXPECT_LT(viewer->orientation.w, 0.9999F);
    EXPECT_LT(viewer->position.z, 0.0F);
    EXPECT_NEAR(viewer->position.y, 1.6F, 1e-5F);
    EXPECT_FLOAT_EQ(session->getInputSources()[1].state.trigger, 1.0F);
    EXPECT_EQ(session->getInputSources()[1].state.buttons & Session::kTrigger, Session::kTrigger);
}

TEST_F(XrTest, OffersTheSimulatorOnlyInDevelopmentAndWhileTheAppKeepsIt) {
    // clang-format off
    const auto support = [](core::Engine& engine) {
        std::optional<platform::SystemAnswer> answer;
        engine.getService<Xr>().getSupport(Session::Mode::ImmersiveVr, {}, [&answer](const platform::SystemAnswer& value) { answer = value; });
        return answer;
    };
    // clang-format on

    {
        test::EngineFixture fixture;
        const std::optional<platform::SystemAnswer> answer = support(fixture.engine());
        ASSERT_TRUE(answer.has_value());
        EXPECT_NE(answer->state, platform::SystemAnswer::State::Granted);
    }

    test::EngineFixture fixture({{"haylen.json", R"({"debug": {"xrSimulator": false}})"}}, nullptr, {.development = true});
    const std::optional<platform::SystemAnswer> answer = support(fixture.engine());
    ASSERT_TRUE(answer.has_value());
    EXPECT_NE(answer->state, platform::SystemAnswer::State::Granted);
}

// A runtime waits for the end of every frame that the engine began, also of one that draws nothing.
TEST_F(XrTest, EndsEachFrameThatItBeganAlsoWithoutDrawing) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Focused);
    fixture.frames(3);
    EXPECT_GT(runtime.begins, 0);
    EXPECT_EQ(runtime.ends, runtime.begins);

    const auto drawn = runtime.begins;
    fixture.device().setTakingFrames(false);
    fixture.frames(3);
    EXPECT_EQ(runtime.begins, drawn + 3);
    EXPECT_EQ(runtime.ends, runtime.begins);
    EXPECT_FALSE(engine.isDrawing());
}

TEST_F(XrTest, LetsTheRuntimeGoOnceTheOwnerOfTheSessionEnds) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    auto owner = std::make_unique<core::LifetimeSource>();
    request(engine, {.mode = Session::Mode::ImmersiveVr}, owner->getLifetime());
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    fixture.frames(1);
    EXPECT_EQ(engine.getService<Xr>().getSessions().size(), 1U);

    owner.reset();
    fixture.frames(1);
    EXPECT_EQ(runtime.released, 1);
    EXPECT_EQ(runtime.getSession(), nullptr);
    EXPECT_TRUE(engine.getService<Xr>().getSessions().empty());
    EXPECT_EQ(opening->session->getState(), Session::State::Ended);
}

// The runtime ends a session on its own, as a headset that the person takes off does, and a runtime that fails to open one answers why.
TEST_F(XrTest, EndsTheSessionThatTheRuntimeEndsAndAnswersARuntimeThatFails) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const core::ScopedConnection heard = listen(engine);
    runtime.grant(Session::Mode::ImmersiveVr);
    add(engine, runtime);
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Ended, SessionClient::EventKind::Unsupported, "The headset lacks the feature.");
    ASSERT_TRUE(opening.has_value());
    EXPECT_EQ(opening->refusal, Xr::Refusal::Unsupported);
    EXPECT_EQ(opening->message, "The headset lacks the feature.");
    fixture.frames(1);
    EXPECT_EQ(runtime.released, 1);

    opening.reset();
    runtime.failOpening("The compositor of the headset stopped.");
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    ASSERT_TRUE(opening.has_value());
    EXPECT_EQ(opening->refusal, Xr::Refusal::Failed);
    EXPECT_NE(opening->message.find("The compositor of the headset stopped."), std::string::npos);
    fixture.frames(1);
    EXPECT_TRUE(engine.getService<Xr>().getSessions().empty());
    EXPECT_TRUE(states.empty());
}

// A runtime that leaves, such as one whose plugin ends, lets its open session go at once, the app hears that the session ended, and the frames that follow never reach the runtime.
TEST_F(XrTest, EndsTheSessionOfARuntimeThatLeaves) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const core::ScopedConnection heard = listen(engine);
    const RuntimesClient runtimes = engine.getClient<RuntimesClient>();
    runtime.grant(Session::Mode::ImmersiveVr);
    const HaylenHandle added = runtimes.add(runtime.getClient(), test::Owners::make(engine));
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Ready);
    runtime.getSession()->report(Session::State::Focused);
    ASSERT_TRUE(opening.has_value());
    ASSERT_NE(opening->session, nullptr);
    fixture.frames(2);
    const int begins = runtime.begins;
    EXPECT_GT(begins, 0);

    runtimes.remove(added);
    EXPECT_EQ(runtime.released, 1);
    EXPECT_EQ(opening->session->getState(), Session::State::Ended);
    fixture.frames(2);
    EXPECT_EQ(runtime.begins, begins);
    EXPECT_TRUE(engine.getService<Xr>().getSessions().empty());
    ASSERT_FALSE(states.empty());
    EXPECT_EQ(states.back(), Session::State::Ended);
    EXPECT_EQ(std::ranges::count(states, Session::State::Ended), 1);
}

// Two requests for an immersive session may wait for the same runtimes, and only the first one opens its session, since the person sees one immersive world at a time.
TEST_F(XrTest, OpensOneImmersiveSessionForRequestsThatWaitTogether) {
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    runtime.grant(Session::Mode::ImmersiveVr);
    runtime.holdsSupport = true;
    add(engine, runtime);
    std::optional<Xr::Opening> first;
    engine.getService<Xr>().requestSession({.mode = Session::Mode::ImmersiveVr}, {}, [&first](Xr::Opening value) { first = std::move(value); });
    request(engine, {.mode = Session::Mode::ImmersiveVr});

    runtime.grantHeldSupport();
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(Session::State::Focused);
    ASSERT_TRUE(first.has_value());
    EXPECT_NE(first->session, nullptr);
    ASSERT_TRUE(opening.has_value());
    EXPECT_EQ(opening->session, nullptr);
    EXPECT_EQ(opening->refusal, Xr::Refusal::Failed);
    EXPECT_EQ(engine.getService<Xr>().getSessions().size(), 1U);
}

// The engine passes over a runtime that left before it answered whether it runs a mode, and asks the next one.
TEST_F(XrTest, PassesOverARuntimeThatLeavesBeforeItAnswers) {
    test::TestXrRuntime first;
    test::TestXrRuntime last;
    test::EngineFixture fixture;
    core::Engine& engine = fixture.engine();
    const RuntimesClient runtimes = engine.getClient<RuntimesClient>();
    first.grant(Session::Mode::ImmersiveVr);
    last.holdsSupport = true;
    add(engine, first);
    const HaylenHandle added = runtimes.add(last.getClient(), test::Owners::make(engine));
    request(engine, {.mode = Session::Mode::ImmersiveVr});
    EXPECT_EQ(first.getSession(), nullptr);

    // The app waits for no answer of a runtime that is gone, whose late answer reaches nothing.
    runtimes.remove(added);
    fixture.frames(1);
    last.grantHeldSupport();
    EXPECT_FALSE(last.request.has_value());
    EXPECT_NE(first.getSession(), nullptr);
}

} // namespace haylen::xr
