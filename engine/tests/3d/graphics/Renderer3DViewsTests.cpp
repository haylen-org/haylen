#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "3d/graphics/SessionViews3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/ClipGroup3D.hpp"
#include "haylen/3d/graphics/DebugDraw3D.hpp"
#include "haylen/3d/graphics/DecalInstance3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/PlanarCamera3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Water3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/xr/Layer.hpp"
#include "haylen/xr/RuntimeImages.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/TrackingClient.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FailingSource.hpp"
#include "support/MaterialShaders.hpp"
#include "support/Owners.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::graphics3d {

// Draws the views of a frame on the null device: group cameras that share one preparation of the world, render targets that keep the depth of their views, mirrors whose material reads their own target, panoramas and skies captured from the world, and worlds whose pipelines compile before their first view.
class Renderer3DViewsTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        data.indices = {0, 1, 2};
        mesh = Mesh3D::create(fixture.engine().getGraphics(), data);
        group.position = {0.0F, 0.0F, 10.0F};
        left = group;
        left.viewport = {0.0F, 0.0F, 0.5F, 1.0F};
        right = group;
        right.viewport = {0.5F, 0.0F, 0.5F, 1.0F};
        right.position = {0.5F, 0.0F, 10.0F};
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Renderer3D>();
    }

    [[nodiscard]] gpu::NullDevice& getGpu() {
        return fixture.device().getGpu();
    }

    MeshInstance3D addAt(math::Vec3 position, const Material3D& material) {
        return world->add({.mesh = mesh, .materials = {material}, .transform = math::Mat4::compose(position, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    }

    // Draws the scene in every frame from now on.
    void drawEachFrame(std::function<void(core::Engine&)> draw) {
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>(std::move(draw)));
    }

    // Draws frames until the answer came, and tells whether the light of the sky was on its way in the first views and there in the last one.
    [[nodiscard]] bool waitsForLight(const bool& answered) {
        bool waited = false;
        bool lit = false;
        // clang-format off
        const bool done = fixture.frameUntil([this, &answered, &waited, &lit] {
            if (getRenderer().getStats().views > 0) {
                lit = !getRenderer().isBakingEnvironments() && !getRenderer().isSettling();
                waited = waited || !lit;
            }

            return answered;
        }, std::chrono::seconds(60));
        // clang-format on
        return done && waited && lit;
    }

    [[nodiscard]] int countDrawingPasses() {
        int count = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            count += pass.draws > 0 ? 1 : 0;
        }

        return count;
    }

    [[nodiscard]] int countStereoPasses() {
        int count = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            count += pass.views == gpu::Device::kMultiviewViews ? 1 : 0;
        }

        return count;
    }

    // Counts the passes of the last frame that draw the count of views in the debug group of a step of the views, such as the G-buffer, the effects of the screen or the steps between the surfaces and the output.
    [[nodiscard]] int countPasses(std::string_view debugGroup, int views) {
        int count = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            const bool inGroup = pass.groups.find(debugGroup) != std::string::npos;
            count += inGroup && pass.views == views ? 1 : 0;
        }

        return count;
    }

    // Counts the draws of the last frame in the passes of a debug group, such as the shadows or the surfaces of the views, without those of a hidden preparation.
    [[nodiscard]] int countDraws(std::string_view debugGroup) {
        int count = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            const bool hidden = pass.groups.find("haylen-preparation3d") != std::string::npos;
            count += !hidden && pass.groups.find(debugGroup) != std::string::npos ? pass.draws : 0;
        }

        return count;
    }

    // Draws the world until a view shows it whole on a device that compiles its pipelines in the background, and every program of the world is ready.
    [[nodiscard]] bool showsWorld() {
        getGpu().holdPipelines(true);
        drawEachFrame([this](core::Engine&) { getRenderer().render(world, group); });
        const bool waited = fixture.frameUntil([this] { return getRenderer().isCompilingPipelines(); });
        getGpu().holdPipelines(false);
        const bool shown = fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().views == 1; });
        fixture.frames(2);
        return waited && shown && fixture.frameUntil([this] { return !getRenderer().isCapturing(); });
    }

    // Returns the sentence of the refusal of the call, or an empty one when it draws.
    [[nodiscard]] static std::string refusal(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "";
    }

    // Draws a panorama of the world from the camera and returns it, failing the test when it does not arrive.
    [[nodiscard]] std::optional<Renderer3D::Capture> drawPanorama(const Camera3D& from, const Renderer3D::PanoramaOptions& options) {
        std::optional<Renderer3D::Capture> captured;
        std::string failure;
        const core::LifetimeSource owner;
        // clang-format off
        getRenderer().capturePanorama(world, from, options, [&captured, &failure](core::Result<Renderer3D::Capture> capture) {
            if (capture.isOk()) {
                captured = std::move(capture).getValue();
            } else {
                failure = capture.getFailure().message;
            }
        }, owner.getLifetime());
        // clang-format on
        EXPECT_TRUE(fixture.frameUntil([&captured, &failure] { return captured.has_value() || !failure.empty(); }, std::chrono::seconds(60)));
        EXPECT_TRUE(failure.empty()) << failure;
        return captured;
    }

    // The engine asks the runtime until it stops, so the runtime outlives it.
    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    Mesh3D mesh;
    Camera3D group;
    Camera3D left;
    Camera3D right;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// Views of one frame that see hundreds of lights cull side by side on the workers, where none of them makes or changes anything of the GPU, and the compute programs list the lights of every view.
TEST_F(Renderer3DViewsTest, ListsTheLightsOfManyViewsOfAFrameThatCullSideBySide) {
    constexpr int kSide = 4;
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    LightInstance3D lamp;
    for (int index = 0; index < 400; ++index) {
        const math::Vec3 position{static_cast<float>(index % 20) * 0.5F - 5.0F, static_cast<float>(index / 20) * 0.5F - 5.0F, 1.0F};
        lamp = world->addLight({.type = lighting3d::Light3D::Type::Point, .position = position, .range = 2.0F});
    }

    // clang-format off
    drawEachFrame([this](core::Engine& engine) {
        constexpr float kPart = 1.0F / static_cast<float>(kSide);
        for (int index = 0; index < kSide * kSide; ++index) {
            Camera3D camera = group;
            camera.viewport = {static_cast<float>(index % kSide) * kPart, static_cast<float>(index / kSide) * kPart, kPart, kPart};
            engine.getService<Renderer3D>().render(world, camera);
        }
    });
    // clang-format on
    fixture.frames(1);
    world->setLight(lamp, {.type = lighting3d::Light3D::Type::Point, .position = {0.0F, 0.0F, 2.0F}, .range = 2.0F});
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().dispatches, 3 * kSide * kSide);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The subcameras of a group camera draw a view each, while the group sees the world once for all of them, so the shadows of its lights draw once and every view draws what the group sees.
TEST_F(Renderer3DViewsTest, DrawsTheSubcamerasOfAGroupWithOnePreparationOfTheWorld) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    // clang-format off
    drawEachFrame([this](core::Engine&) {
        getRenderer().render(world, left);
        getRenderer().render(world, right);
    });
    // clang-format on
    fixture.frames(2);
    const std::size_t separatePasses = getGpu().getLastFrame().passes.size();
    const Renderer3D::Stats separate = getRenderer().getStats();
    EXPECT_EQ(separate.views, 2U);

    const std::array<const Camera3D*, 2> subcameras{&left, &right};
    // clang-format off
    drawEachFrame([this, &subcameras](core::Engine&) {
        getRenderer().renderGroup(world, group, subcameras);
    });
    // clang-format on
    fixture.frames(2);
    const Renderer3D::Stats grouped = getRenderer().getStats();
    EXPECT_EQ(grouped.views, 2U);
    EXPECT_EQ(grouped.instances, separate.instances);
    EXPECT_EQ(grouped.shadowTiles * 2, separate.shadowTiles);
    EXPECT_EQ(getGpu().getLastFrame().passes.size() + 1, separatePasses);
}

// The views of a group share their draws, so an occluder skips an instance only when it hides it from the eye of every subcamera, though the camera of the group sees nothing of it.
TEST_F(Renderer3DViewsTest, SkipsWhatOccludersHideFromEverySubcameraOfAGroup) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    left.position = {-2.5F, 0.0F, 10.0F};
    const math::Mat4 place = math::Mat4::compose({0.0F, 0.0F, 5.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const OccluderInstance3D wall = world->addOccluder({.transform = place, .size = {2.0F, 2.0F}});
    const std::array<const Camera3D*, 2> subcameras{&left, &right};
    // clang-format off
    drawEachFrame([this, &subcameras](core::Engine&) {
        getRenderer().renderGroup(world, group, subcameras);
    });
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 0U);
    EXPECT_EQ(getRenderer().getStats().instances, 2U);

    world->setOccluder(wall, {.transform = place, .size = {4.0F, 4.0F}});
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().occlusionCulled, 2U);
    EXPECT_EQ(getRenderer().getStats().instances, 0U);
}

// The views of an XR session draw side by side into the one image of its runtime with one preparation of the world, which the device takes once and lets go once the session ends, the runtime hears the planes of the camera that their depth spans, and the mirror draws the first eye again into the window.
TEST_F(Renderer3DViewsTest, DrawsTheViewsOfAnXrSessionIntoTheImageOfItsRuntime) {
    static_cast<void>(addAt({0.0F, 1.6F, -2.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    core::Engine& engine = fixture.engine();
    runtime.grant(xr::Session::Mode::ImmersiveVr);
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    Renderer3D::SessionOptions options;
    // clang-format off
    drawEachFrame([this, &session, &options](core::Engine&) {
        getRenderer().renderSession(world, *session, group, options);
    });
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_EQ(getGpu().getExternalImageCount(), 2U);
    ASSERT_TRUE(runtime.depthRange.has_value());
    EXPECT_FLOAT_EQ(runtime.depthRange->x, group.nearPlane);
    EXPECT_FLOAT_EQ(runtime.depthRange->y, group.farPlane);
    fixture.frames(3);
    EXPECT_EQ(getGpu().getExternalImageCount(), 2U);

    options.mirror = true;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().views, 3U);

    provided->report(xr::Session::State::Ended);
    fixture.frames(static_cast<int>(xr::RuntimeImages::kKeptFrames) + 2);
    EXPECT_EQ(getRenderer().getStats().views, 0U);
    EXPECT_EQ(getGpu().getExternalImageCount(), 0U);
    EXPECT_EQ(engine.getError(), nullptr);
}

// Without a budget of its own, the adaptive quality takes the time between two frames from the session that paces them, here a headset of 72 hertz beside a window of 60 hertz, whose frames come late for the headset and in time for the window.
TEST_F(Renderer3DViewsTest, FollowsTheFrameRateOfARunningXrSessionInTheAdaptiveQuality) {
    constexpr double kPassed = 0.019;
    core::Engine& engine = fixture.engine();
    getGpu().measureFrames(0.016);
    getRenderer().setQuality({.adaptive = Quality3D::Adaptive{}});

    std::shared_ptr<xr::Session> session;
    // clang-format off
    drawEachFrame([this, &session](core::Engine&) {
        if (session != nullptr) {
            getRenderer().renderSession(world, *session, group);
        } else {
            getRenderer().render(world, group);
        }
    });
    // clang-format on
    fixture.frames(20, kPassed);
    EXPECT_EQ(getRenderer().getStats().views, 1U);
    ASSERT_TRUE(getRenderer().getQualityAdaptation().has_value());
    EXPECT_EQ(getRenderer().getQualityAdaptation()->resolutionScale, 1.0F);

    runtime.grant(xr::Session::Mode::ImmersiveVr);
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    fixture.frames(20, kPassed);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_LT(getRenderer().getQualityAdaptation()->resolutionScale, 1.0F);
    EXPECT_EQ(engine.getError(), nullptr);
}

// The views of a session of augmented reality show the image of the camera that its runtime publishes behind the world, one background for each eye, which both eyes draw in one draw of a pass of two views, unless the app turns the image off.
TEST_F(Renderer3DViewsTest, ShowsTheImageOfTheCameraOfAnArSessionBehindTheWorld) {
    static_cast<void>(addAt({0.0F, 1.6F, -2.0F}, Material3D::create()));
    core::Engine& engine = fixture.engine();
    runtime.layered = true;
    runtime.grant(xr::Session::Mode::ImmersiveAr);
    const std::vector<std::byte> pixels(16, std::byte{0x80});
    // clang-format off
    runtime.track = [&pixels](const xr::TrackingClient& tracking) {
        for (std::uint32_t view = 0; view < 2; ++view) {
            tracking.setCameraPixels({.view = view, .u = math::Vec3{0.0F, 1.0F, 0.0F}, .v = math::Vec3{1.0F, 0.0F, 0.0F}}, {.pixels = pixels, .width = 2, .height = 2, .stride = 8});
        }
    };
    // clang-format on
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveAr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    group.samples = 1;
    Renderer3D::SessionOptions options{.cameraImage = false};
    // clang-format off
    drawEachFrame([this, &session, &options](core::Engine&) {
        getRenderer().renderSession(world, *session, group, options);
    });
    // clang-format on
    fixture.frames(2);
    ASSERT_EQ(session->getCameras().size(), 2U);
    const std::size_t plain = getRenderer().getStats().drawCalls;

    options.cameraImage = true;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(getRenderer().getStats().drawCalls, plain + 1);
    EXPECT_EQ(engine.getError(), nullptr);
    provided->report(xr::Session::State::Ended);
    fixture.frames(1);
}

// The views of a session of augmented reality take the ambient light of the room that its runtime estimates, so a change of the estimate reaches the lights of the views in the next frame, unless the app keeps the ambient light of its environment.
TEST_F(Renderer3DViewsTest, LightsTheViewsOfAnArSessionWithTheLightOfTheRoom) {
    static_cast<void>(addAt({0.0F, 1.6F, -2.0F}, Material3D::create()));
    core::Engine& engine = fixture.engine();
    runtime.walks = false;
    runtime.grant(xr::Session::Mode::ImmersiveAr);
    float lux = 400.0F;
    // clang-format off
    runtime.track = [&lux](const xr::TrackingClient& tracking) {
        tracking.setLight({.ambientIntensity = lux, .ambientColor = math::Color::white(), .mainIntensity = 0.0F, .mainColor = math::Color::white(), .mainDirection = math::Vec3{0.0F, -1.0F, 0.0F}}, {});
    };
    // clang-format on
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveAr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    Renderer3D::SessionOptions options;
    // clang-format off
    drawEachFrame([this, &session, &options](core::Engine&) {
        getRenderer().renderSession(world, *session, group, options);
    });
    // clang-format on
    fixture.frames(4);
    ASSERT_TRUE(session->getLight().has_value());
    const std::size_t still = getRenderer().getStats().uploadedBytes;
    lux = 800.0F;
    fixture.frames(1);

    // The views stay where they are, so only the light of the room changes what they read of the lights.
    EXPECT_GE(getRenderer().getStats().uploadedBytes, still + Renderer3D::kLightsBlockSize);

    options.lightEstimate = false;
    fixture.frames(4);
    const std::size_t kept = getRenderer().getStats().uploadedBytes;
    lux = 200.0F;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().uploadedBytes, kept);
    EXPECT_EQ(engine.getError(), nullptr);
    provided->report(xr::Session::State::Ended);
    fixture.frames(1);
}

// The views of a session of augmented reality hide the world behind the room by the depth that its runtime measures, one draw of the depth for each eye, whose pixels reach the GPU once for each depth that the runtime publishes, unless the app turns the occlusion off.
TEST_F(Renderer3DViewsTest, HidesTheWorldBehindTheRoomThatAnArSessionMeasures) {
    static_cast<void>(addAt({0.0F, 1.6F, -2.0F}, Material3D::create()));
    core::Engine& engine = fixture.engine();
    runtime.grant(xr::Session::Mode::ImmersiveAr);
    const std::array<float, 4> meters{1.5F, 1.5F, 0.0F, 3.0F};
    bool measuring = true;
    // clang-format off
    runtime.track = [&meters, &measuring](const xr::TrackingClient& tracking) {
        if (!measuring) {
            return;
        }

        for (std::uint32_t view = 0; view < 2; ++view) {
            tracking.setDepth({.view = view, .pixels = std::as_bytes(std::span(meters)), .width = 2, .height = 2, .stride = 8, .unit = xr::TrackingClient::DepthUnit::Meters, .u = math::Vec3{1.0F, 0.0F, 0.0F}, .v = math::Vec3{0.0F, 1.0F, 0.0F}});
        }
    };
    // clang-format on
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveAr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    Renderer3D::SessionOptions options{.depthOcclusion = false};
    // clang-format off
    drawEachFrame([this, &session, &options](core::Engine&) {
        getRenderer().renderSession(world, *session, group, options);
    });
    // clang-format on
    fixture.frames(2);
    ASSERT_EQ(session->getDepths().size(), 2U);
    const std::size_t plain = getRenderer().getStats().drawCalls;

    options.depthOcclusion = true;
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().drawCalls, plain + 2);
    const std::size_t measured = getGpu().getLastFrame().imageWriteBytes;

    measuring = false;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().drawCalls, plain + 2);
    EXPECT_EQ(getGpu().getLastFrame().imageWriteBytes + 2 * meters.size() * sizeof(std::uint16_t), measured);
    EXPECT_EQ(engine.getError(), nullptr);
    provided->report(xr::Session::State::Ended);
    fixture.frames(1);
}

// The eyes of a runtime that hands them out as the two layers of one image draw the world and the steps after it in passes of two views, which the first eye draws and both eyes tone into their layers, while eyes that take several samples draw each in a pass of their own, since a pass of two views draws images of one sample.
TEST_F(Renderer3DViewsTest, DrawsBothEyesOfAnXrSessionInOnePassOfTwoViews) {
    const MeshInstance3D first = addAt({0.0F, 1.6F, -2.0F}, Material3D::create());
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    core::Engine& engine = fixture.engine();
    runtime.layered = true;
    runtime.grant(xr::Session::Mode::ImmersiveVr);
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    group.samples = 1;
    // clang-format off
    drawEachFrame([this, &session](core::Engine&) {
        // The head of the test runtime walks one meter along x in each frame, so the camera walks back under it and the eyes keep the world in sight.
        group.position.x = -static_cast<float>(runtime.begins);
        getRenderer().renderSession(world, *session, group);
    });
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countStereoPasses(), 1);

    // The antialiasing, the effects of the lens, the automatic exposure and the resolution scale run on both eyes at once in passes of two views, past the five passes of the exposure, which measure the light of both eyes into images of one layer, so both eyes take one exposure.
    group.antialiasing = "fxaa";
    group.post.effects = {{"bloom"}, {"lens"}};
    group.autoExposure = Camera3D::AutoExposure{};
    group.resolutionScale = 0.75F;
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_GT(countPasses("haylen-post3d", gpu::Device::kMultiviewViews), 3);
    EXPECT_EQ(countPasses("haylen-post3d", 1), 5);
    EXPECT_EQ(engine.getError(), nullptr);

    // An antialiasing that follows the motion of the surfaces reads the G-buffer, which both eyes draw in one pass of two views too.
    group.antialiasing = "temporal";
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", gpu::Device::kMultiviewViews), 1);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // The effects of the screen read the G-buffer of both eyes and write the light of their screen into a layer for each eye, which the lit surfaces of the pass of two views read at the layer of their eye.
    group.effects = {"ambientOcclusion", "screenReflections"};
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_GT(countPasses("haylen-effects3d", gpu::Device::kMultiviewViews), 1);
    EXPECT_EQ(countPasses("haylen-effects3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // The lights that cast their shadows as volumes or onto a plane mark and lower the shadows of both eyes at once.
    const Mesh3D box = Mesh3D::create(engine.getGraphics(), Primitives3D::box({}), {.shadowVolume = true});
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .transform = math::Mat4::compose({0.0F, 1.0F, -3.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Directional, .castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Volume}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 4.0F, -3.0F}, .castsShadows = true, .shadowMethod = lighting3d::Light3D::ShadowMethod::Planar, .shadowPlane = math::Plane3D::fromNormal({0.0F, 1.0F, 0.0F}, 0.0F)}));
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-effects3d", 1), 0);
    EXPECT_GT(countPasses("haylen-effects3d", gpu::Device::kMultiviewViews), 6);
    EXPECT_EQ(engine.getError(), nullptr);

    // A soft surface fades over the depth of the G-buffer that both eyes drew, which it reads at the layer of its eye.
    const graphics3d::Shaders3D& shaders = engine.getService<graphics3d::Graphics3DPlugin>().getShaders();
    Material3D::Options soft{.alphaMode = Material3D::AlphaMode::Blend, .softDistance = 0.5F};
    soft.shader = shaders.getSurface("particle");
    MeshData3D quad;
    quad.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.5F, 0.5F, 0.0F}, {-0.5F, 0.5F, 0.0F}};
    quad.normals.assign(4, {0.0F, 0.0F, 1.0F});
    quad.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    quad.indices = {0, 1, 2, 0, 2, 3};
    static_cast<void>(world->add({.mesh = Mesh3D::create(engine.getGraphics(), quad), .materials = {Material3D::create(soft)}, .transform = math::Mat4::compose({0.0F, 1.6F, -2.5F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", gpu::Device::kMultiviewViews), 1);
    EXPECT_EQ(engine.getError(), nullptr);

    // An outline draws its mask and searches it for both eyes at once after the G-buffer, and each eye draws its layer of the outline over its image.
    world->setOutline(first, RenderWorld3D::Outline{});
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", gpu::Device::kMultiviewViews), 3);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // A mask that limits an effect of the lens to the instances it covers draws for both eyes at once, and the effect mixes both eyes through it.
    group.post.effects = {{.name = "bloom", .mask = Camera3D::PostMask{}}, {.name = "lens"}};
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", gpu::Device::kMultiviewViews), 4);
    EXPECT_EQ(countPasses("haylen-gbuffer3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // The lines of a debug drawing that test depth draw over each eye against its layer of the depth of the G-buffer of both eyes.
    const core::LifetimeSource drawing;
    // clang-format off
    const core::Connection drawer = getRenderer().addDebugDrawer("stereo3d", [](DebugDraw3D& draw) {
        draw.drawBox(math::Box3D{{-1.0F, 0.0F, -4.0F}, {1.0F, 2.0F, -2.0F}}, math::Color::white(), {.depthTest = true});
    }, drawing.getLifetime());
    // clang-format on
    engine.getService<debug::DebugPlugin>().setDrawing("stereo3d", true);
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(engine.getError(), nullptr);

    // Logarithmic depth draws both eyes at once with the numbers that both eyes share.
    group.logarithmicDepth = true;
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_GT(countStereoPasses(), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // Weighted transparency draws the sums and the revealage of both eyes at once and lays them over both eyes.
    group.transparency = Camera3D::Transparency::Weighted;
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_GT(countPasses("haylen-surfaces3d", gpu::Device::kMultiviewViews), 3);
    EXPECT_EQ(countPasses("haylen-surfaces3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // A transmissive surface reads the copy of the light of both eyes, which one pass of two views copies, at the layer of its eye.
    static_cast<void>(addAt({0.5F, 1.6F, -2.2F}, Material3D::create({.transmission = 1.0F})));
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-surfaces3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    // A camera that clears only its depth keeps the light that its blended surfaces add for both eyes in a second color of two layers.
    group.clear = Camera3D::Clear::Depth;
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 1U);
    EXPECT_EQ(countPasses("haylen-surfaces3d", 1), 0);
    EXPECT_EQ(engine.getError(), nullptr);

    group.samples = 4;
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_EQ(getRenderer().getStats().stereoViews, 0U);
    EXPECT_EQ(countStereoPasses(), 0);
    EXPECT_EQ(engine.getError(), nullptr);
}

// The surfaces read the face of their triangles, so the eyes draw in a pass each on a device whose passes of two views tell no face.
TEST(Renderer3DViewsDeviceTest, DrawsEachEyeInAPassOfItsOwnWhereAPassOfTwoViewsTellsNoFace) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.multiviewFaces = false;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    test::TestXrRuntime runtime;
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    core::Engine& engine = fixture.engine();
    runtime.layered = true;
    runtime.grant(xr::Session::Mode::ImmersiveVr);
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    ASSERT_NE(runtime.getSession(), nullptr);
    runtime.getSession()->report(xr::Session::State::Ready);
    runtime.getSession()->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = Mesh3D::create(engine.getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}, .transform = math::Mat4::compose({0.0F, 1.6F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &session](core::Engine& drawn) { drawn.getService<Renderer3D>().renderSession(world, *session, {.samples = 1}); }));
    fixture.frames(3);
    EXPECT_EQ(engine.getService<Renderer3D>().getStats().views, 2U);
    EXPECT_EQ(engine.getService<Renderer3D>().getStats().stereoViews, 0U);
    EXPECT_EQ(std::ranges::count(dynamic_cast<const gpu::NullDevice&>(engine.getGraphics().getGpu()).getLastFrame().passes, gpu::Device::kMultiviewViews, &gpu::NullDevice::PassRecord::views), 0);
    EXPECT_EQ(engine.getError(), nullptr);
}

// A runtime that composes no layers leaves them to the renderer, which draws each layer for each eye in a view of its own after the world, while a runtime that composes them hands out their images, one for a quad and one for each face of a cube, and the views draw only the world.
TEST_F(Renderer3DViewsTest, DrawsTheLayersOfAnXrSessionThatItsRuntimeDoesNotCompose) {
    static_cast<void>(addAt({0.0F, 1.6F, -2.0F}, Material3D::create()));
    core::Engine& engine = fixture.engine();
    runtime.grant(xr::Session::Mode::ImmersiveVr);
    engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
    std::shared_ptr<xr::Session> session;
    engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [&session](xr::Xr::Opening opening) { session = opening.session; });
    test::TestXrRuntime::Session* provided = runtime.getSession();
    ASSERT_NE(provided, nullptr);
    provided->report(xr::Session::State::Ready);
    provided->report(xr::Session::State::Focused);
    ASSERT_NE(session, nullptr);

    xr::Layer::Shape panel = xr::Layer::getDefaultShape(xr::Layer::Kind::Quad, session->getSpace());
    panel.pose.position = {0.0F, 1.6F, -1.0F};
    panel.layout = xr::Layer::Layout::SideBySide;
    panel.pixelWidth = 512;
    panel.pixelHeight = 256;
    const xr::Layer::Shape sky = xr::Layer::getDefaultShape(xr::Layer::Kind::Cube, session->getSpace());
    const core::LifetimeSource owner;
    const std::shared_ptr<xr::Layer> drawnPanel = session->addLayer(panel, owner.getLifetime());
    const std::shared_ptr<xr::Layer> drawnSky = session->addLayer(sky, owner.getLifetime());
    EXPECT_FALSE(drawnPanel->isComposed());
    EXPECT_EQ(drawnPanel->getTarget().getWidth(), 512);
    EXPECT_EQ(drawnSky->getFaceTarget(5).getWidth(), 1024);
    EXPECT_THROW(static_cast<void>(drawnSky->getTarget()), std::logic_error);

    // clang-format off
    drawEachFrame([this, &session](core::Engine&) {
        getRenderer().renderSession(world, *session, group);
    });
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 6U);

    // A layer that the app moves behind the viewer leaves the view of each eye.
    const std::size_t shown = getRenderer().getStats().instances;
    panel.pose.position = {0.0F, 1.6F, 3.0F};
    drawnPanel->setShape(panel);
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().instances, shown - 2U);

    drawnPanel->remove();
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().views, 4U);
    EXPECT_TRUE(drawnPanel->isRemoved());
    EXPECT_FALSE(drawnPanel->getTarget().isValid());

    runtime.composesLayers = true;
    const std::shared_ptr<xr::Layer> composedPanel = session->addLayer(panel, owner.getLifetime());
    drawnSky->remove();
    const std::shared_ptr<xr::Layer> composedSky = session->addLayer(sky, owner.getLifetime());
    EXPECT_TRUE(composedPanel->isComposed());
    EXPECT_EQ(provided->getLayers().size(), 2U);
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_EQ(getGpu().getExternalImageCount(), 2U + 1U + xr::Layer::kFaces);
    EXPECT_TRUE(composedSky->getFaceTarget(3).isValid());

    composedPanel->remove();
    EXPECT_EQ(provided->getLayers().size(), 1U);
    EXPECT_EQ(engine.getError(), nullptr);
}

// A subcamera that lies wholly outside the destination draws nothing, and the next one that shows leads the group.
TEST_F(Renderer3DViewsTest, LeadsTheGroupWithTheFirstSubcameraThatShows) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    Camera3D outside = left;
    outside.viewport = {2.0F, 0.0F, 0.5F, 1.0F};
    const std::array<const Camera3D*, 3> subcameras{&outside, &left, &right};
    // clang-format off
    drawEachFrame([this, &subcameras](core::Engine&) {
        getRenderer().renderGroup(world, group, subcameras);
    });
    // clang-format on
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_GT(getRenderer().getStats().shadowTiles, 0U);
}

// A group camera refuses what it cannot draw before any of its subcameras draws.
TEST_F(Renderer3DViewsTest, RefusesGroupsThatCannotDraw) {
    const std::array<const Camera3D*, 2> subcameras{&left, &right};
    EXPECT_THROW(getRenderer().renderGroup(world, group, subcameras), std::logic_error);

    Camera3D eyes = group;
    eyes.stereo = Camera3D::Stereo{};
    const std::array<const Camera3D*, 2> stereoSubcamera{&left, &eyes};
    const std::array<const Camera3D*, 2> missing{&left, nullptr};
    std::vector<const Camera3D*> many(Renderer3D::kMaxSubcameras + 1, &left);
    std::vector<std::string> errors;
    // clang-format off
    drawEachFrame([&](core::Engine&) {
        errors.clear();
        errors.push_back(refusal([&] { getRenderer().renderGroup(nullptr, group, subcameras); }));
        errors.push_back(refusal([&] { getRenderer().renderGroup(world, group, std::span<const Camera3D* const>{}); }));
        errors.push_back(refusal([&] { getRenderer().renderGroup(world, group, many); }));
        errors.push_back(refusal([&] { getRenderer().renderGroup(world, eyes, subcameras); }));
        errors.push_back(refusal([&] { getRenderer().renderGroup(world, group, missing); }));
        errors.push_back(refusal([&] { getRenderer().renderGroup(world, group, stereoSubcamera); }));
    });
    // clang-format on
    fixture.frames(1);

    EXPECT_EQ(errors, (std::vector<std::string>{
                          "A 3D view needs a render world to draw.",
                          "A group camera draws from 1 to 16 subcameras.",
                          "A group camera draws from 1 to 16 subcameras.",
                          "A group camera sees for its subcameras through one sight, so it takes no stereo. Give each eye a subcamera of its own.",
                          "Every subcamera of a group camera must be a camera.",
                          "A subcamera of a group camera draws one view, so it takes no stereo. Give each eye a subcamera of its own.",
                      }));
    EXPECT_EQ(getRenderer().getStats().views, 0U);
}

// A view into a render target that keeps its depth writes the depth of its opaque surfaces there after its light, once for each view, while a memoryless target and a target without depth take only the light.
TEST_F(Renderer3DViewsTest, WritesTheDepthOfItsViewsIntoARenderTargetThatKeepsIt) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({0.0F, 0.0F, 1.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})));
    graphics::Device& device = fixture.engine().getGraphics();
    graphics::RenderTarget target = device.createRenderTarget(64, 32, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .sampleCount = 4, .depthTexture = true});
    std::vector<Camera3D> cameras{group};
    // clang-format off
    drawEachFrame([this, &target, &cameras](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        for (const Camera3D& camera : cameras) {
            getRenderer().render(world, camera);
        }

        engine.getFrameComposer().endCapture();
    });
    // clang-format on
    fixture.frames(1);

    // The view draws its samples and resolves them, its depth pass draws the opaque surface alone, the capture takes the image and the screen draws nothing of it.
    const gpu::NullDevice::FrameRecord& frame = getGpu().getLastFrame();
    ASSERT_EQ(frame.passes.size(), 5U);
    EXPECT_EQ(frame.passes[0].draws, 2);
    EXPECT_EQ(frame.passes[2].colors, 0U);
    EXPECT_EQ(frame.passes[2].draws, 1);
    EXPECT_EQ(frame.passes[3].draws, 1);
    EXPECT_TRUE(frame.passes[4].swapchain);

    cameras = {left, right};
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 8U);

    target = device.createRenderTarget(64, 32, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .sampleCount = 4, .memoryless = true});
    cameras = {group};
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 4U);

    target = device.createRenderTarget(64, 32);
    fixture.frames(1);
    EXPECT_EQ(getGpu().getLastFrame().passes.size(), 4U);
}

// A mirror draws into a render target that its own material reads, which shows the image of the frame before, since the views of a frame draw before the captures take them, and never samples the target that a pass draws into.
TEST_F(Renderer3DViewsTest, ShowsTheImageOfTheFrameBeforeOnAMirrorThatSeesItself) {
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics::RenderTarget reflection = device.createRenderTarget(64, 64, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float});
    const Camera3D::Screen mirror{.lowerLeft = {-1.0F, -1.0F, 0.0F}, .lowerRight = {1.0F, -1.0F, 0.0F}, .upperLeft = {-1.0F, 1.0F, 0.0F}};
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.model = Material3D::Model::Unlit, .baseColorTexture = reflection.getTexture()})));
    static_cast<void>(addAt({0.0F, 0.0F, 2.0F}, Material3D::create()));
    // clang-format off
    drawEachFrame([this, &reflection, &mirror](core::Engine& engine) {
        const std::optional<Camera3D> reflected = PlanarCamera3D::reflect(group, mirror);
        ASSERT_TRUE(reflected.has_value());
        engine.getFrameComposer().beginCapture(reflection);
        getRenderer().render(world, *reflected);
        engine.getFrameComposer().endCapture();
        getRenderer().render(world, group);
    });
    // clang-format on
    fixture.frames(3);

    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(getRenderer().getStats().views, 2U);
    EXPECT_GE(countDrawingPasses(), 5);
}

// The world that a planar water mirrors draws once more while the water lies in the view. A camera that looks at the sky above it, that looks from so high that the view ends before the water or that looks away from it draws its own view alone, and so does every camera while the water is hidden.
TEST_F(Renderer3DViewsTest, MirrorsTheWorldInAWaterOnlyWhileTheViewReachesIt) {
    Graphics3DPlugin& plugin = fixture.engine().getService<Graphics3DPlugin>();
    const Material3D material = Material3D::create({.shader = plugin.getShaders().getSurface("water")});
    world->addPart(plugin.createWater({.material = material, .waves = math::GerstnerWaves3D({{}}), .reflections = Water3D::Reflections::Planar}));
    const MeshInstance3D pond = world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {material}});
    drawEachFrame([this](core::Engine&) { getRenderer().render(world, group); });

    const math::Quat down = math::Quat::fromAxisAngle(math::Vec3::right(), -math::Math::kHalfPi);
    const math::Quat up = math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi);
    const std::array<std::pair<Camera3D, std::size_t>, 5> views{{{{.position = {0.0F, 10.0F, 0.0F}, .rotation = down}, 2}, {{.position = {0.0F, 10.0F, 0.0F}, .rotation = up}, 1}, {{.position = {0.0F, 2000.0F, 0.0F}, .rotation = down, .farPlane = 1000.0F}, 1}, {{.position = {0.0F, 1.0F, 10.0F}}, 2}, {{.position = {0.0F, 1.0F, -10.0F}}, 1}}};
    for (const auto& [camera, count] : views) {
        group = camera;
        fixture.frames(2);
        ASSERT_EQ(fixture.engine().getError(), nullptr) << camera.position.y;
        EXPECT_EQ(getRenderer().getStats().views, count) << camera.position.y << " " << camera.position.z;
    }

    group = views.front().first;
    world->setVisible(pond, false);
    fixture.frames(2);
    EXPECT_EQ(getRenderer().getStats().views, 1U);
}

// A mirror that comes into sight draws before the view that shows it, which keeps its picture and what it gathered over its frames, so nothing flickers as the mirror comes and leaves.
TEST_F(Renderer3DViewsTest, KeepsTheHistoryOfAViewWhileAMirrorComesAndLeavesBeforeIt) {
    const graphics::RenderTarget reflection = fixture.engine().getGraphics().createRenderTarget(64, 64, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float});
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    bool mirrors = false;
    // clang-format off
    drawEachFrame([this, &reflection, &mirrors](core::Engine& engine) {
        if (mirrors) {
            engine.getFrameComposer().beginCapture(reflection);
            getRenderer().render(world, right, {.feedsWorld = true});
            engine.getFrameComposer().endCapture();
        }

        getRenderer().render(world, group);
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().stillViews == 1; }));

    getGpu().holdPipelines(true);
    for (const bool shown : {true, false, true}) {
        mirrors = shown;
        fixture.frames(1);
        EXPECT_EQ(getRenderer().getStats().views, shown ? 2U : 1U);
        EXPECT_EQ(getRenderer().getStats().stillViews, 1U) << "The view started its history over.";
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank.";
    }

    getGpu().holdPipelines(false);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A frame that reads the screen back draws into an image that then covers the screen, and the view in it is the view of the frames before and after it, so taking a picture never makes it start its history over or go blank.
TEST_F(Renderer3DViewsTest, KeepsTheHistoryOfAViewWhileThePictureOfTheScreenIsTaken) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    drawEachFrame([this](core::Engine&) { getRenderer().render(world, group); });
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().stillViews == 1; }));

    getGpu().holdPipelines(true);
    int pictures = 0;
    for (const bool taken : {true, false, true, true, false}) {
        if (taken) {
            fixture.engine().captureScreen([&pictures](const core::Result<graphics::Image>& picture) { pictures += picture.isOk() ? 1 : 0; });
        }

        fixture.frames(1);
        EXPECT_EQ(getRenderer().getStats().views, 1U);
        EXPECT_EQ(getRenderer().getStats().stillViews, 1U) << "The view started its history over.";
        EXPECT_FALSE(getRenderer().isCompilingPipelines()) << "The view waits as one that never showed.";
    }

    getGpu().holdPipelines(false);
    EXPECT_TRUE(fixture.frameUntil([&pictures] { return pictures == 3; }));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A warning of low memory lets go of the pipelines that nothing drew with for a whole round, while those of the view on the screen stay, and a view that comes back makes its own again and shows.
TEST_F(Renderer3DViewsTest, LetsGoOfIdlePipelinesWhenTheSystemRunsLowOnMemory) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto glass = std::make_shared<RenderWorld3D>();
    static_cast<void>(glass->add({.mesh = mesh, .materials = {Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})}}));
    bool shown = true;
    // clang-format off
    drawEachFrame([this, &glass, &shown](core::Engine&) {
        getRenderer().render(world, right);
        if (shown) {
            getRenderer().render(glass, left);
        }
    });
    const auto count = [this] {
        std::vector<gpu::Device::Pool> pools;
        getGpu().readPools(pools);
        return std::ranges::find(pools, "pipelines", &gpu::Device::Pool::name)->used;
    };
    // clang-format on
    const platform::Event warning{.type = platform::Event::Type::LowMemory, .memoryLevel = platform::Event::MemoryLevel::Warning};
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().views == 2; }));
    fixture.frames(4);
    const auto all = count();

    shown = false;
    fixture.engine().handleEvent(warning);
    fixture.frames(4);
    EXPECT_EQ(count(), all) << "A pipeline that drew a moment ago left.";

    for (int round = 0; round < 2; ++round) {
        fixture.engine().getGraphics().followPipelines(graphics::Device::kPipelineRound);
        fixture.frames(1);
    }

    fixture.engine().handleEvent(warning);
    fixture.frames(4);
    EXPECT_LT(count(), all);
    EXPECT_EQ(getRenderer().getStats().views, 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1);

    shown = true;
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().views == 2; }));
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A view that opens beside another one, such as a small map, waits for its own pipelines alone, so the view that the person already sees stays on the screen instead of going blank until they compiled.
TEST_F(Renderer3DViewsTest, KeepsAViewOnTheScreenWhileAViewThatOpensBeforeItWaitsForItsPipelines) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const auto map = std::make_shared<RenderWorld3D>();
    static_cast<void>(map->add({.mesh = mesh, .materials = {Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})}}));
    bool opened = false;
    // clang-format off
    drawEachFrame([this, &map, &opened](core::Engine&) {
        if (opened) {
            getRenderer().render(map, left);
        }

        getRenderer().render(world, right);
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().views == 1; }));
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1);

    getGpu().holdPipelines(true);
    opened = true;
    fixture.frames(2);
    EXPECT_TRUE(getRenderer().isCompilingPipelines());
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view that was ready went blank with the one that waits.";

    getGpu().holdPipelines(false);
    fixture.frames(2);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A view that nobody saw yet waits for the passes of its effects, its antialiasing and its display as it waits for its surfaces, so no picture without them comes first. All of them start in its first frame, so the frame after the last one compiled shows the view.
TEST_F(Renderer3DViewsTest, ShowsANewViewOnlyOnceThePassesOfItsScreenCompiled) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    bool shown = true;
    // clang-format off
    drawEachFrame([this, &shown](core::Engine&) {
        if (shown) {
            getRenderer().render(world, group);
        }
    });
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && getRenderer().getStats().views == 1; }));

    shown = false;
    fixture.frames(1);
    getGpu().holdPipelines(true);
    group.effects = {"ambientOcclusion"};
    group.antialiasing = "fxaa";
    group.post.effects = {{"bloom"}, {"lens"}};
    shown = true;
    fixture.frames(2);
    EXPECT_TRUE(getRenderer().isCompilingPipelines());
    EXPECT_FALSE(fixture.engine().isFrameComplete());
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 0);

    getGpu().holdPipelines(false);
    fixture.frames(1);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_TRUE(fixture.engine().isFrameComplete());
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A camera that names another effect, another antialiasing or temporal upscaling keeps the ones that its view shows until the programs of the new ones compiled, so the picture never leaves the screen, while the rest of the camera moves on. Programs that were ready once come back at once.
TEST_F(Renderer3DViewsTest, KeepsTheCameraOfAViewUntilTheProgramsOfTheNewOneCompiled) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    ASSERT_TRUE(showsWorld());

    const Camera3D plain = group;
    getGpu().holdPipelines(true);
    group.post.effects = {{"bloom"}};
    group.antialiasing = "temporal";
    group.upscaling = Camera3D::Upscaling::Temporal;
    group.resolutionScale = 0.5F;
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as its effect came.";
        EXPECT_EQ(countDraws("bloom"), 0);
        EXPECT_TRUE(fixture.engine().isFrameComplete());
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_GT(countDraws("bloom"), 0);

    const Camera3D glowing = std::exchange(group, plain);
    fixture.frames(1);
    EXPECT_EQ(countDraws("bloom"), 0);
    group = glowing;
    fixture.frames(1);
    EXPECT_GT(countDraws("bloom"), 0);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A view whose camera starts to trace paths shows its surfaces until the programs of that camera compiled, and one whose camera stops shows the image of the paths until those of its surfaces did, so the picture never leaves the screen. The pass of the surfaces draws the image of the paths over the depth of the surfaces that it shows, so it holds one draw more than theirs.
TEST_F(Renderer3DViewsTest, KeepsThePictureOfAViewWhileItsCameraStartsAndStopsToTracePaths) {
    MeshData3D data;
    data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
    data.normals.assign(3, {0.0F, 0.0F, 1.0F});
    data.indices = {0, 1, 2};
    mesh = Mesh3D::create(fixture.engine().getGraphics(), data, {.dynamic = true});
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.doubleSided = true})));
    ASSERT_TRUE(showsWorld());
    const int surfaces = countDraws("haylen-surfaces3d");

    getGpu().holdPipelines(true);
    group.pathTracing = PathTracing3D{.samples = 2};
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as the paths came.";
        EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces) << "The surfaces left before the paths came.";
        EXPECT_TRUE(fixture.engine().isFrameComplete());
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().findPathTracing(world, group)->state == PathTracing3D::State::Done && !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces + 1);

    // The logarithmic depth gives the surfaces programs that the view never drew through.
    getGpu().holdPipelines(true);
    group.pathTracing.reset();
    group.logarithmicDepth = true;
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as the surfaces came.";
        EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces + 1) << "The image of the paths left before the surfaces came.";
        EXPECT_TRUE(fixture.engine().isFrameComplete());
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An object that joins a world on the screen with a material that nothing drew before stays out of every pass, its shadow too, until its programs compiled, while the objects around it draw on. It then comes in whole, and another one with a copy of its material comes at once, as one does that the app prepared, hidden in the world or in a world of its own.
TEST_F(Renderer3DViewsTest, BringsAnObjectInWholeOnceItsProgramsCompiled) {
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    ASSERT_TRUE(showsWorld());
    fixture.frames(1);
    const int surfaces = countDraws("haylen-surfaces3d");
    const int shadows = countDraws("haylen-shadows3d");

    getGpu().holdPipelines(true);
    const Material3D::Options masked{.alphaMode = Material3D::AlphaMode::Mask, .doubleSided = true};
    const MeshInstance3D enemy = addAt({1.0F, 0.0F, 0.0F}, Material3D::create(masked));
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as the object came.";
        EXPECT_TRUE(fixture.engine().isFrameComplete());
        EXPECT_TRUE(world->isAwaitingPipelines(enemy));
        EXPECT_TRUE(world->isVisible(enemy));
        EXPECT_GE(countDraws("haylen-surfaces3d"), surfaces);
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this, enemy] { return !world->isAwaitingPipelines(enemy) && !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces + 1);
    EXPECT_GT(countDraws("haylen-shadows3d"), shadows);

    const MeshInstance3D second = addAt({-1.0F, 0.0F, 0.0F}, Material3D::create(masked));
    fixture.frames(1);
    EXPECT_FALSE(world->isAwaitingPipelines(second));
    EXPECT_FALSE(getRenderer().isCapturing());

    // clang-format off
    const auto prepare = [this](const std::shared_ptr<RenderWorld3D>& prepared) {
        const core::LifetimeSource owner;
        bool ready = false;
        getRenderer().prepareWorld(prepared, group, [&ready](const core::Result<void>& answer) { ready = answer.isOk(); }, owner.getLifetime());
        return fixture.frameUntil([&ready] { return ready; });
    };
    // clang-format on
    const MeshInstance3D hidden = world->add({.mesh = mesh, .materials = {Material3D::create({.alphaMode = Material3D::AlphaMode::Blend})}, .visible = false});
    ASSERT_TRUE(prepare(world));
    world->setVisible(hidden, true);
    fixture.frames(1);
    EXPECT_FALSE(world->isAwaitingPipelines(hidden)) << "An object that the app prepared in the world waited.";

    const Material3D apart = Material3D::create({.alphaMode = Material3D::AlphaMode::Mask});
    const std::shared_ptr<RenderWorld3D> stage = std::make_shared<RenderWorld3D>();
    static_cast<void>(stage->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    static_cast<void>(stage->add({.mesh = mesh, .materials = {apart}}));
    ASSERT_TRUE(prepare(stage));
    const MeshInstance3D brought = addAt({0.0F, 1.0F, 0.0F}, apart);
    fixture.frames(1);
    EXPECT_FALSE(world->isAwaitingPipelines(brought)) << "An object that the app prepared in a world of its own waited.";
    EXPECT_FALSE(getRenderer().isCapturing());
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An object on the screen that takes a material with other programs, or whose material changes into one, goes on with the one before in every pass, its shadow too, until the programs compiled, and then changes at once. A material whose programs drew before changes in the same frame.
TEST_F(Renderer3DViewsTest, KeepsTheMaterialOfAnObjectUntilTheProgramsOfTheNextOneCompiled) {
    using AlphaMode = Material3D::AlphaMode;
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    const Material3D worn = Material3D::create();
    const MeshInstance3D wall = addAt({0.0F, 0.0F, 0.0F}, worn);
    ASSERT_TRUE(showsWorld());
    fixture.frames(1);
    const int surfaces = countDraws("haylen-surfaces3d");
    const int shadows = countDraws("haylen-shadows3d");

    // clang-format off
    const auto drawnMode = [this] {
        world->showKept(true);
        const AlphaMode mode = world->getInstances().materials.front().front().getOptions().alphaMode;
        world->showKept(false);
        return mode;
    };
    const auto expectKept = [&](const Material3D& next, AlphaMode before, AlphaMode after) {
        for (int frame = 0; frame < 6; ++frame) {
            fixture.frames(1);
            EXPECT_EQ(drawnMode(), before) << "The object changed before the programs of its material compiled.";
            EXPECT_GE(countDraws("haylen-shadows3d"), shadows) << "The shadow of the object left.";
            EXPECT_GE(countDraws("haylen-surfaces3d"), surfaces) << "The object left the view.";
            EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as the material came.";
            EXPECT_TRUE(fixture.engine().isFrameComplete());
            EXPECT_TRUE(world->isAwaitingPipelines(wall));
            EXPECT_EQ(world->getMaterials(wall).front(), next);
        }

        getGpu().holdPipelines(false);
        ASSERT_TRUE(fixture.frameUntil([this, wall] { return !world->isAwaitingPipelines(wall); }));
        EXPECT_EQ(drawnMode(), after);
        ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    };
    // clang-format on

    getGpu().holdPipelines(true);
    const Material3D masked = Material3D::create({.alphaMode = AlphaMode::Mask});
    world->setMaterials(wall, {masked});
    expectKept(masked, AlphaMode::Opaque, AlphaMode::Mask);

    getGpu().holdPipelines(true);
    world->setMaterials(wall, {worn});
    fixture.frames(1);
    EXPECT_FALSE(world->isAwaitingPipelines(wall)) << "A material that drew before waited.";
    EXPECT_EQ(drawnMode(), AlphaMode::Opaque);

    Material3D changing = worn;
    changing.setOptions({.alphaMode = AlphaMode::Blend, .doubleSided = true});
    expectKept(worn, AlphaMode::Opaque, AlphaMode::Blend);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// An object on the screen that takes a mesh with other attributes goes on with the mesh and the material before until the programs of both compiled, while the app reads the mesh, the bounds and the hits of the next one at once. A mesh that no longer holds what it showed cannot go on.
TEST_F(Renderer3DViewsTest, KeepsTheMeshOfAnObjectUntilTheProgramsOfTheNextOneCompiled) {
    graphics::Device& device = fixture.engine().getGraphics();
    const MeshData3D plain = Primitives3D::box({.size = {1.0F, 1.0F, 1.0F}});
    MeshData3D painted = Primitives3D::box({.size = {4.0F, 4.0F, 4.0F}});
    painted.colors.assign(painted.positions.size(), math::Color::white());
    Mesh3D before = Mesh3D::create(device, plain, {.dynamic = true});
    const Mesh3D next = Mesh3D::create(device, painted, {.pickable = true});
    const MeshInstance3D wall = world->add({.mesh = before, .materials = {Material3D::create()}});
    ASSERT_TRUE(showsWorld());
    fixture.frames(1);
    const int surfaces = countDraws("haylen-surfaces3d");

    getGpu().holdPipelines(true);
    const Material3D masked = Material3D::create({.alphaMode = Material3D::AlphaMode::Mask});
    world->setMesh(wall, next);
    world->setMaterials(wall, {masked});
    for (int frame = 0; frame < 6; ++frame) {
        world->setTransform(wall, math::Mat4::compose({0.1F * static_cast<float>(frame), 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
        fixture.frames(1);
        EXPECT_GE(countDraws("haylen-surfaces3d"), surfaces) << "The object left the view.";
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as the mesh came.";
        EXPECT_TRUE(world->isRedressing(wall)) << "The object changed before the programs of its mesh compiled.";
        EXPECT_EQ(world->getMesh(wall), next);
        EXPECT_EQ(world->getMaterials(wall).front(), masked);
        EXPECT_FLOAT_EQ(world->getBounds(wall).radius, next.getSphere().radius);
        EXPECT_TRUE(world->raycast({{0.0F, 1.5F, 10.0F}, {0.0F, 0.0F, -1.0F}}, {}).has_value()) << "The ray missed the mesh that the app gave.";
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this, wall] { return !world->isAwaitingPipelines(wall); }));
    EXPECT_FALSE(world->isRedressing(wall));
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));

    const MeshInstance3D crate = world->add({.mesh = before, .materials = {Material3D::create()}, .transform = math::Mat4::compose({3.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    fixture.frames(2);
    ASSERT_FALSE(world->isAwaitingPipelines(crate));
    getGpu().holdPipelines(true);
    MeshData3D bare = plain;
    bare.uv0.clear();
    bare.normals.clear();
    bare.tangents.clear();
    world->setMesh(crate, Mesh3D::create(device, bare));
    fixture.frames(1);
    ASSERT_TRUE(world->isRedressing(crate));
    before.updateVertices(device, plain, 0);
    fixture.frames(1);
    EXPECT_FALSE(world->isRedressing(crate)) << "The object went on with a mesh that holds something else.";
    getGpu().holdPipelines(false);
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A surface that reflects a sky of its own never shows without it, so one that comes into a world that shows waits for the programs of that sky as for its own, and the first picture of a world waits for them too.
TEST_F(Renderer3DViewsTest, HoldsASurfaceUntilTheSkyThatItReflectsCanBake) {
    using Sky = lighting3d::Environment3D::Sky;
    const graphics::Texture image = fixture.engine().getGraphics().createTexture(4, 2, math::Color::white());
    const Material3D plain = Material3D::create({.reflectionEnvironment = lighting3d::Environment3D::create({.sky = Sky::Color, .resolution = 16})});
    const Material3D mirror = Material3D::create({.reflectionEnvironment = lighting3d::Environment3D::create({.sky = Sky::Panorama, .texture = image, .resolution = 16})});
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, plain));
    ASSERT_TRUE(showsWorld());

    getGpu().holdPipelines(true);
    const MeshInstance3D arrival = addAt({1.0F, 0.0F, 0.0F}, mirror);
    for (int frame = 0; frame < 4; ++frame) {
        fixture.frames(1);
        EXPECT_TRUE(world->isAwaitingPipelines(arrival)) << frame;
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank.";
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this, arrival] { return !world->isAwaitingPipelines(arrival); }));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The first shadows of a view change the programs of every surface, so the surfaces draw on without them until those programs compiled.
TEST_F(Renderer3DViewsTest, BringsTheFirstShadowsOnceTheProgramsOfEverySurfaceCompiled) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    ASSERT_TRUE(showsWorld());

    getGpu().holdPipelines(true);
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view went blank as its first shadows came.";
        EXPECT_GE(countDraws("haylen-surfaces3d"), 1);
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_GT(countDraws("haylen-shadows3d"), 0);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The first fog and the first decal of a view need larger programs, so the surfaces draw on without them until those programs compiled, and then take them all. An object that the decal reaches later draws on through the program it had.
TEST_F(Renderer3DViewsTest, BringsTheFirstFogAndDecalsWithoutLosingASurface) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({2.0F, 0.0F, 0.0F}, Material3D::create({.doubleSided = true})));
    ASSERT_TRUE(showsWorld());
    const int surfaces = countDraws("haylen-surfaces3d");
    ASSERT_GE(surfaces, 2);

    getGpu().holdPipelines(true);
    const DecalInstance3D decal = world->addDecal({.size = {0.5F, 0.5F, 0.5F}});
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces) << "A surface left the view as its first decal came.";
        EXPECT_EQ(getRenderer().getStats().decals, 0U);
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().decals == 1; }));
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces);

    getGpu().holdPipelines(true);
    world->setDecal(decal, {.position = {2.0F, 0.0F, 0.0F}, .size = {0.5F, 0.5F, 0.5F}});
    group.fog = lighting3d::Fog3D::create({});
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces) << "A surface left the view as the decal and the fog reached it.";
    }

    getGpu().holdPipelines(false);
    fixture.frames(3);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces + 1) << "The fog lays one draw of its own over the background, beside every surface.";
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A sun that lit the world shines on while the programs of its first cookie compile, so the world never goes dark for a picture.
TEST_F(Renderer3DViewsTest, KeepsALightShiningWhileThePictureItShinesThroughComes) {
    const math::Vec3 down{0.0F, -1.0F, -1.0F};
    const LightInstance3D sun = world->addLight({.direction = down});
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    ASSERT_TRUE(showsWorld());
    ASSERT_EQ(getRenderer().getStats().lights, 1U);
    const int surfaces = countDraws("haylen-surfaces3d");

    getGpu().holdPipelines(true);
    world->setLight(sun, {.direction = down, .cookie = fixture.engine().getGraphics().createDynamicTexture(2, 2, math::Color::white())});
    for (int frame = 0; frame < 6; ++frame) {
        fixture.frames(1);
        EXPECT_EQ(getRenderer().getStats().lights, 1U) << "The sun went out as its first cookie came.";
        EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces);
    }

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); }));
    fixture.frames(1);
    EXPECT_EQ(getRenderer().getStats().lights, 1U);
    EXPECT_EQ(countDraws("haylen-surfaces3d"), surfaces);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The app reads the mesh and the materials that it gave after a frame that failed while the views drew what the object goes on with, and an object that takes its mesh back keeps the material that it shows until the next one compiled.
TEST_F(Renderer3DViewsTest, AnswersWithTheMeshOfTheAppAfterAFrameThatFailedAndAsTheObjectTakesItBack) {
    using AlphaMode = Material3D::AlphaMode;
    graphics::Device& device = fixture.engine().getGraphics();
    const MeshData3D plain = Primitives3D::box({.size = {1.0F, 1.0F, 1.0F}});
    MeshData3D painted = plain;
    painted.colors.assign(painted.positions.size(), math::Color::white());
    const Mesh3D before = Mesh3D::create(device, plain);
    const Mesh3D next = Mesh3D::create(device, painted);
    const MeshInstance3D wall = world->add({.mesh = before, .materials = {Material3D::create()}});
    ASSERT_TRUE(showsWorld());

    // clang-format off
    const auto readDrawn = [this] {
        world->showKept(true);
        const RenderWorld3D::Instances instances = world->getInstances();
        const std::pair drawn{instances.meshes.front(), instances.materials.front().front().getOptions().alphaMode};
        world->showKept(false);
        return drawn;
    };
    // clang-format on
    test::FailingSource source;
    fixture.engine().getFrameComposer().addSource(source);
    getGpu().holdPipelines(true);
    const Material3D masked = Material3D::create({.alphaMode = AlphaMode::Mask});
    world->setMesh(wall, next);
    world->setMaterials(wall, {masked});
    fixture.frames(1);
    for (const test::FailingSource::Step step : {test::FailingSource::Step::Prepare, test::FailingSource::Step::Upload}) {
        source.failing = step;
        fixture.frames(1);
        source.failing = test::FailingSource::Step::None;
        EXPECT_TRUE(fixture.engine().clearError());
        EXPECT_EQ(world->getMesh(wall), next);
        EXPECT_EQ(world->getMaterials(wall).front(), masked);
        EXPECT_EQ(readDrawn(), std::pair(before, AlphaMode::Opaque));
    }

    world->setMesh(wall, before);
    fixture.frames(1);
    EXPECT_TRUE(world->isRedressing(wall)) << "The material came before its programs compiled.";
    EXPECT_EQ(world->getMesh(wall), before);
    EXPECT_EQ(world->getMaterials(wall).front(), masked);
    EXPECT_EQ(readDrawn(), std::pair(before, AlphaMode::Opaque));

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([this, wall] { return !world->isAwaitingPipelines(wall); }));
    EXPECT_FALSE(world->isRedressing(wall));
    EXPECT_EQ(readDrawn(), std::pair(before, AlphaMode::Mask));
    fixture.engine().getFrameComposer().removeSource(source);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A cap that the app changes into one that closes no cut shows its sentence on the error screen once something that comes to the view gathers the programs of its section: another camera, which the end of a frame asks for, an object that joins the section, or an object beside it that gives the view other passes. The error screen fails no more after that, and once the app mended the cap the view draws whole, with the object that came.
TEST_F(Renderer3DViewsTest, ShowsTheRefusalOfWhatComesToAViewAndDrawsItOnceTheAppMendedIt) {
    Material3D cap = Material3D::create();
    const ClipGroup3D section = world->addClipGroup({.planes = {{.normal = {0.0F, 1.0F, 0.0F}, .distance = -50.0F}}, .cap = cap});
    std::vector<MeshInstance3D> objects{addAt({0.0F, 0.0F, 0.0F}, Material3D::create())};
    world->joinClipGroup(objects.front(), section);
    ASSERT_TRUE(showsWorld());

    // clang-format off
    const auto changeCamera = [this] {
        group.depthPrepass = true;
    };
    const auto joinSection = [this, &objects, section] {
        objects.push_back(addAt({1.0F, 0.0F, 0.0F}, Material3D::create({.alphaMode = Material3D::AlphaMode::Mask})));
        world->joinClipGroup(objects.back(), section);
    };
    const auto addPasses = [this, &objects] {
        objects.push_back(addAt({-1.0F, 0.0F, 0.0F}, Material3D::create({.stencil = Material3D::Stencil{}})));
    };
    // clang-format on
    for (const auto& [name, bring] : std::initializer_list<std::pair<std::string_view, std::function<void()>>>{{"a camera", changeCamera}, {"an object of the section", joinSection}, {"an object with passes", addPasses}}) {
        SCOPED_TRACE(name);
        cap.setOptions({.alphaMode = Material3D::AlphaMode::Blend});
        fixture.frames(1);
        ASSERT_EQ(fixture.engine().getError(), nullptr) << "The plane cuts nothing, so no draw reads the cap.";

        bring();
        ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().getError() != nullptr; }));
        EXPECT_TRUE(std::string_view(fixture.engine().getError()->what()).starts_with("A cap closes a cut with a solid face")) << fixture.engine().getError()->what();
        ASSERT_TRUE(fixture.frameUntil([this] { return !getRenderer().isCapturing(); })) << "The refused preparation fails in every frame of the error screen.";

        cap.setOptions({});
        EXPECT_TRUE(fixture.engine().clearError());
        fixture.frames(3);
        ASSERT_TRUE(fixture.frameUntil([this] { return fixture.engine().isFrameComplete() && !getRenderer().isCapturing(); }));
        EXPECT_EQ(getRenderer().getStats().instances, objects.size());
        for (const MeshInstance3D object : objects) {
            EXPECT_FALSE(world->isAwaitingPipelines(object)) << "An object stayed out of the view.";
        }
    }
}

// An app that moves a number of many materials in every frame, an option of the standard surface or a uniform of a shader, draws them without allocating, though the renderer keeps how each one looked.
TEST_F(Renderer3DViewsTest, MovesTheNumbersOfManyMaterialsWithoutAllocating) {
    const graphics::Shader glow = graphics::Shader::parse(test::MaterialShaders::read("surface-glow"));
    std::vector<Material3D> standard;
    std::vector<Material3D> glowing;
    for (int index = 0; index < 100; ++index) {
        const float across = static_cast<float>(index % 10) - 4.5F;
        const float up = static_cast<float>(index / 10) * 0.5F - 2.5F;
        static_cast<void>(addAt({across, up, 0.0F}, standard.emplace_back(Material3D::create())));
        static_cast<void>(addAt({across, up, -2.0F}, glowing.emplace_back(Material3D::create({.model = Material3D::Model::Unlit, .shader = glow}))));
    }

    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    float moved = 0.0F;
    Material3D::Options options;
    const std::size_t drawn = measure([&](core::Engine&) {
        moved += 0.01F;
        options.roughness = moved;
        for (std::size_t index = 0; index < standard.size(); ++index) {
            standard[index].setOptions(options);
            glowing[index].set("glow_color", math::Color{moved, moved, moved, 1.0F});
        }

        getRenderer().render(world, group);
    });
    // clang-format on
    EXPECT_EQ(getRenderer().getStats().views, 1U);
    EXPECT_EQ(drawn, empty);
}

// The views of a group camera and of a render target that keeps its depth draw the same frame again without allocating.
TEST_F(Renderer3DViewsTest, DrawsGroupsAndTargetDepthWithoutAllocating) {
    for (int index = 0; index < 20; ++index) {
        static_cast<void>(addAt({static_cast<float>(index % 5) - 2.0F, static_cast<float>(index / 5) - 2.0F, 0.0F}, Material3D::create()));
    }

    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(64, 64, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .sampleCount = 4, .depthTexture = true});
    const std::array<const Camera3D*, 2> subcameras{&left, &right};
    // clang-format off
    const auto measure = [&](std::function<void(core::Engine&)> draw) {
        drawEachFrame(std::move(draw));
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    const std::size_t empty = measure([](core::Engine&) {});
    const std::size_t drawn = measure([&](core::Engine& engine) {
        getRenderer().renderGroup(world, group, subcameras);
        engine.getFrameComposer().beginCapture(target);
        getRenderer().render(world, group);
        engine.getFrameComposer().endCapture();
    });
    // clang-format on
    EXPECT_EQ(drawn, empty);
}

// A panorama draws a capture for each face of a cube around the camera, or for each slice of each eye of a stereo camera and the two faces straight up and down, and lays them out as the six faces of a cube or as an equirectangular image, the eye that comes first on top.
TEST_F(Renderer3DViewsTest, DrawsAPanoramaInTheLayoutItNames) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    group.autoExposure = Camera3D::AutoExposure{};
    const std::optional<Renderer3D::Capture> sphere = drawPanorama(group, {.layout = Renderer3D::PanoramaLayout::Equirectangular, .size = 8});
    ASSERT_TRUE(sphere.has_value());
    EXPECT_EQ(sphere->image.getWidth(), 16);
    EXPECT_EQ(sphere->image.getHeight(), 8);
    EXPECT_EQ(sphere->tiles, 6);
    EXPECT_EQ(sphere->changes, (std::vector<std::string>{"The panorama keeps the exposure of the camera without its automatic exposure, so every direction shows the same light."}));

    group.autoExposure.reset();
    const std::optional<Renderer3D::Capture> cube = drawPanorama(group, {.layout = Renderer3D::PanoramaLayout::Cube, .size = 8});
    ASSERT_TRUE(cube.has_value());
    EXPECT_EQ(cube->image.getWidth(), 48);
    EXPECT_EQ(cube->image.getHeight(), 8);

    group.stereo = Camera3D::Stereo{};
    const std::optional<Renderer3D::Capture> stereo = drawPanorama(group, {.size = 8});
    ASSERT_TRUE(stereo.has_value());
    EXPECT_EQ(stereo->image.getWidth(), 16);
    EXPECT_EQ(stereo->image.getHeight(), 16);
    EXPECT_EQ(stereo->tiles, 2 * Renderer3D::kPanoramaSlices + 2);
    EXPECT_FALSE(getRenderer().isCapturing());
}

// A panorama refuses a size beyond the largest image, a camera with an oblique plane or a background image, and a world it cannot draw.
TEST_F(Renderer3DViewsTest, RefusesPanoramasItCannotDraw) {
    const auto ignore = [](core::Result<Renderer3D::Capture>) {};
    Camera3D cut = group;
    cut.obliquePlane = math::Plane3D{{0.0F, 0.0F, 1.0F}, 0.0F};
    Camera3D backdrop = group;
    backdrop.clear = Camera3D::Clear::Image;
    EXPECT_EQ(refusal([&] { getRenderer().capturePanorama(nullptr, group, {}, ignore); }), "A panorama of a 3D view needs a render world to draw.");
    EXPECT_EQ(refusal([&] { getRenderer().capturePanorama(world, group, {.size = 0}, ignore); }), "The size of a panorama must be from 1 to 8192 pixels, so its image stays within 16384 pixels on a side.");
    EXPECT_EQ(refusal([&] { getRenderer().capturePanorama(world, group, {.layout = Renderer3D::PanoramaLayout::Cube, .size = 4096}, ignore); }), "The size of a panorama must be from 1 to 2730 pixels, so its image stays within 16384 pixels on a side.");
    EXPECT_EQ(refusal([&] { getRenderer().capturePanorama(world, cut, {}, ignore); }), "A panorama looks in every direction, so its camera takes no oblique plane.");
    EXPECT_EQ(refusal([&] { getRenderer().capturePanorama(world, backdrop, {}, ignore); }), "A panorama looks in every direction, so its camera clears to a color instead of a background image, which fits one view.");
    EXPECT_FALSE(getRenderer().isCapturing());
}

// A sky draws the six faces of a cube in one frame into images of half floats of the resolution it asks for, which the environment takes in the next frame as a sky of faces with its other options as they were.
TEST_F(Renderer3DViewsTest, CapturesASkyIntoTheFacesOfAnEnvironment) {
    static_cast<void>(addAt({0.0F, 0.0F, -2.0F}, Material3D::create()));
    const lighting3d::Environment3D environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio, .intensity = 2.0F});
    std::optional<std::string> answer;
    const core::LifetimeSource owner;
    getRenderer().captureSky(world, group, environment, {.resolution = 8}, [&answer](const core::Result<void>& result) { answer = result.isOk() ? std::string() : result.getFailure().message; }, owner.getLifetime());
    EXPECT_TRUE(getRenderer().isCapturing());
    std::size_t views = 0;
    // clang-format off
    ASSERT_TRUE(fixture.frameUntil([this, &answer, &views] {
        views = std::max(views, getRenderer().getStats().views);
        return answer.has_value();
    }, std::chrono::seconds(60)));
    // clang-format on
    EXPECT_EQ(*answer, "");
    EXPECT_EQ(views, 6U);
    EXPECT_FALSE(getRenderer().isCapturing());

    const lighting3d::Environment3D::Options& options = environment.getOptions();
    EXPECT_EQ(options.sky, lighting3d::Environment3D::Sky::Faces);
    EXPECT_EQ(options.intensity, 2.0F);
    for (const graphics::Texture& face : options.faces) {
        ASSERT_TRUE(face.isValid());
        EXPECT_EQ(face.getWidth(), 8);
        EXPECT_EQ(face.getHeight(), 8);
        EXPECT_EQ(face.getColorSpace(), graphics::Texture::ColorSpace::Linear);
    }
}

// A sky whose surfaces still compile answers only once a frame drew all its faces with them, and the environment keeps its sky meanwhile, while the frames of the app stay complete.
TEST_F(Renderer3DViewsTest, CapturesASkyOnlyOnceItsSurfacesCompiled) {
    static_cast<void>(addAt({0.0F, 0.0F, -2.0F}, Material3D::create()));
    const lighting3d::Environment3D environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio});
    getGpu().holdPipelines(true);
    std::optional<std::string> answer;
    const core::LifetimeSource owner;
    getRenderer().captureSky(world, group, environment, {.resolution = 8}, [&answer](const core::Result<void>& result) { answer = result.isOk() ? std::string() : result.getFailure().message; }, owner.getLifetime());
    fixture.frames(5);
    EXPECT_FALSE(answer.has_value());
    EXPECT_TRUE(getRenderer().isCapturing());
    EXPECT_EQ(environment.getOptions().sky, lighting3d::Environment3D::Sky::Studio);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_TRUE(fixture.engine().isFrameComplete());

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([&answer] { return answer.has_value(); }, std::chrono::seconds(60)));
    EXPECT_EQ(*answer, "");
    EXPECT_EQ(environment.getOptions().sky, lighting3d::Environment3D::Sky::Faces);
    EXPECT_FALSE(getRenderer().isCapturing());
}

// The ambient light of a sky comes back from the GPU some frames after its bake, so a captured sky that follows a new environment at once takes the frame that shows it.
TEST_F(Renderer3DViewsTest, CapturesASkyOnlyOnceTheLightOfItsWorldArrived) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    group.environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio, .resolution = 16});
    bool given = false;
    const core::LifetimeSource owner;
    getRenderer().captureSky(world, group, lighting3d::Environment3D::create({}), {.resolution = 8}, [&given](const core::Result<void>& result) { given = result.isOk(); }, owner.getLifetime());
    EXPECT_TRUE(waitsForLight(given));
}

// A sky that changes keeps its old light in the views of the app until the new one arrives, at once from one gradient to another and over some frames from one air to another, while a captured sky that follows the change takes the frame that shows the new light.
TEST_F(Renderer3DViewsTest, CapturesASkyOnlyOnceTheLightOfAChangeArrived) {
    using Sky = lighting3d::Environment3D::Sky;
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const core::LifetimeSource owner;
    for (const Sky sky : {Sky::Gradient, Sky::Atmosphere}) {
        SCOPED_TRACE(core::EnumNames<Sky>::name(sky));
        lighting3d::Environment3D::Options options{.sky = sky, .resolution = 16};
        lighting3d::Environment3D environment = lighting3d::Environment3D::create(options);
        group.environment = environment;
        drawEachFrame([this](core::Engine&) { getRenderer().render(world, group); });
        ASSERT_TRUE(fixture.frameUntil([this] { return getRenderer().getStats().views == 1 && !getRenderer().isBakingEnvironments() && !getRenderer().isSettling(); }, std::chrono::seconds(60)));

        drawEachFrame([](core::Engine&) {});
        fixture.frames(1);
        options.gradient.zenithColor = math::Color::black();
        options.atmosphere.hazeDensity = 1.05F;
        environment.setOptions(options);
        bool given = false;
        getRenderer().captureSky(world, group, lighting3d::Environment3D::create({}), {.resolution = 8}, [&given](const core::Result<void>& result) { given = result.isOk(); }, owner.getLifetime());
        EXPECT_TRUE(waitsForLight(given));
    }
}

// An atmosphere with clouds takes the captured faces as every environment does, and its layers of clouds leave it, since the faces hold what they showed.
TEST_F(Renderer3DViewsTest, CapturesASkyIntoAnEnvironmentWithClouds) {
    lighting3d::Environment3D::Options cloudy{.sky = lighting3d::Environment3D::Sky::Atmosphere};
    cloudy.clouds[0] = lighting3d::Environment3D::CloudLayer{};
    const lighting3d::Environment3D environment = lighting3d::Environment3D::create(cloudy);
    std::optional<std::string> answer;
    const core::LifetimeSource owner;
    getRenderer().captureSky(world, group, environment, {.resolution = 8}, [&answer](const core::Result<void>& result) { answer = result.isOk() ? std::string() : result.getFailure().message; }, owner.getLifetime());
    ASSERT_TRUE(fixture.frameUntil([&answer] { return answer.has_value(); }, std::chrono::seconds(60)));
    EXPECT_EQ(*answer, "");
    EXPECT_EQ(environment.getOptions().sky, lighting3d::Environment3D::Sky::Faces);
    EXPECT_FALSE(environment.getOptions().clouds[0].has_value());
}

// A preparation compiles what the views need for every mesh and material of the world, also those that are hidden, far behind the camera or without a place in its sight, and for their shadows, while the views of the app draw on. The first view of the prepared world then waits for no pipeline.
TEST_F(Renderer3DViewsTest, PreparesTheWholeWorldBeforeItsFirstView) {
    static_cast<void>(world->addLight({.direction = {0.0F, -1.0F, -1.0F}, .castsShadows = true}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    const MeshInstance3D behind = addAt({0.0F, 0.0F, 500.0F}, Material3D::create({.doubleSided = true}));
    const MeshInstance3D hidden = addAt({0.0F, 0.0F, 0.0F}, Material3D::create({.baseColor = {.r = 1.0F, .g = 1.0F, .b = 1.0F, .a = 0.5F}, .alphaMode = Material3D::AlphaMode::Blend}));
    world->setVisible(hidden, false);

    getGpu().holdPipelines(true);
    std::optional<std::string> answer;
    const core::LifetimeSource owner;
    getRenderer().prepareWorld(world, group, [&answer](const core::Result<void>& result) { answer = result.isOk() ? std::string() : result.getFailure().message; }, owner.getLifetime());
    EXPECT_TRUE(getRenderer().isCapturing());
    fixture.frames(5);
    EXPECT_FALSE(answer.has_value());
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_TRUE(fixture.engine().isFrameComplete());

    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([&answer] { return answer.has_value(); }, std::chrono::seconds(60)));
    EXPECT_EQ(*answer, "");
    EXPECT_FALSE(getRenderer().isCapturing());

    getGpu().holdPipelines(true);
    world->setVisible(hidden, true);
    world->setTransform(behind, math::Mat4::compose({1.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    drawEachFrame([this](core::Engine&) { getRenderer().render(world, group); });
    fixture.frames(2);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_EQ(getRenderer().getStats().waitingDraws, 0U);
    EXPECT_EQ(getRenderer().getStats().instances, 3U);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// The programs that hold the effects of the world draw every surface, so a prepared world shows whole at once also where its decal reaches only some of its objects, while the smaller programs of the others compile.
TEST_F(Renderer3DViewsTest, ShowsAPreparedWorldAtOnceWhoseDecalReachesSomeOfItsObjects) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    static_cast<void>(addAt({3.0F, 0.0F, 0.0F}, Material3D::create({.doubleSided = true})));
    static_cast<void>(world->addDecal({.size = {0.5F, 0.5F, 0.5F}}));
    getGpu().holdPipelines(true);
    bool ready = false;
    const core::LifetimeSource owner;
    getRenderer().prepareWorld(world, group, [&ready](const core::Result<void>& result) { ready = result.isOk(); }, owner.getLifetime());
    fixture.frames(2);
    getGpu().holdPipelines(false);
    ASSERT_TRUE(fixture.frameUntil([&ready] { return ready; }));

    getGpu().holdPipelines(true);
    drawEachFrame([this](core::Engine&) { getRenderer().render(world, group); });
    fixture.frames(2);
    EXPECT_FALSE(getRenderer().isCompilingPipelines());
    EXPECT_EQ(getRenderer().getStats().waitingDraws, 0U);
    EXPECT_EQ(getRenderer().getStats().instances, 2U);
    EXPECT_EQ(getRenderer().getStats().decals, 1U);
    EXPECT_EQ(getGpu().getLastFrame().passes.back().draws, 1) << "The view stayed blank for the smaller programs.";

    getGpu().holdPipelines(false);
    fixture.frames(2);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

// A preparation ends without a word with its owner, and refuses a call without a world and a camera with stereo.
TEST_F(Renderer3DViewsTest, EndsAPreparationWithItsOwnerAndRefusesWhatItCannotPrepare) {
    static_cast<void>(addAt({0.0F, 0.0F, 0.0F}, Material3D::create()));
    getGpu().holdPipelines(true);
    bool answered = false;
    const auto answer = [&answered](const core::Result<void>&) { answered = true; };
    core::LifetimeSource owner;
    getRenderer().prepareWorld(world, group, answer, owner.getLifetime());
    fixture.frames(2);
    EXPECT_TRUE(getRenderer().isCapturing());

    owner.end();
    getGpu().holdPipelines(false);
    fixture.frames(5);
    EXPECT_FALSE(getRenderer().isCapturing());
    EXPECT_FALSE(answered);

    Camera3D stereo = group;
    stereo.stereo = Camera3D::Stereo{};
    EXPECT_EQ(refusal([&] { getRenderer().prepareWorld(nullptr, group, answer); }), "The preparation of a 3D world needs a render world.");
    EXPECT_EQ(refusal([&] { getRenderer().prepareWorld(world, stereo, answer); }), "The preparation of a 3D world draws one view, so it takes a camera without stereo.");
}

// A sky refuses a resolution beyond the largest sky, a camera with an oblique plane or a background image, and a world it cannot draw.
TEST_F(Renderer3DViewsTest, RefusesSkiesItCannotCapture) {
    const auto ignore = [](const core::Result<void>&) {};
    const lighting3d::Environment3D environment = lighting3d::Environment3D::create({});
    Camera3D cut = group;
    cut.obliquePlane = math::Plane3D{{0.0F, 0.0F, 1.0F}, 0.0F};
    Camera3D backdrop = group;
    backdrop.clear = Camera3D::Clear::Image;
    EXPECT_EQ(refusal([&] { getRenderer().captureSky(nullptr, group, environment, {}, ignore); }), "A capture of a sky needs a render world to draw.");
    EXPECT_EQ(refusal([&] { getRenderer().captureSky(world, group, environment, {.resolution = 0}, ignore); }), "The resolution of a captured sky must be from 1 to 2048 pixels.");
    EXPECT_EQ(refusal([&] { getRenderer().captureSky(world, cut, environment, {}, ignore); }), "A sky looks in every direction, so the camera that captures it takes no oblique plane.");
    EXPECT_EQ(refusal([&] { getRenderer().captureSky(world, backdrop, environment, {}, ignore); }), "A sky looks in every direction, so the camera that captures it clears to a color instead of a background image, which fits one view.");
    EXPECT_FALSE(getRenderer().isCapturing());
}

} // namespace haylen::graphics3d
