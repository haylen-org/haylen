#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <format>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Capabilities3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Devices.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Traces views on the device of each graphics API, and compares their light with the one that the raster draws where both show the same, and with the sum that light which bounces between even surfaces has.
class GpuPathTracer3DTest : public test::Renderer3DFixture {
  protected:
    // The longest that the program of the paths takes to compile, once for each engine. It is the largest program of the engine, and the WebGPU of SwiftShader, which draws on one thread of the processor, needs minutes for it, about half of this wait, where a GPU needs seconds. Every other wait of the tests stays short, so a trace that hangs fails soon.
    static constexpr std::chrono::minutes kCompileWait{10};
    static constexpr std::chrono::minutes kTraceWait{2};

    // The engine that the tests of one device hand from one to the next, so the program of the paths compiles once for all of them, with the surface that it draws into, which outlives it.
    struct Shared {
        gpu::Api api;
        std::unique_ptr<test::OffscreenSurface> surface;
        std::unique_ptr<test::EngineFixture> fixture;
    };

    static void TearDownTestSuite() {
        shared.reset();
    }

    void SetUp() override {
        if (shared && shared->api != GetParam()) {
            shared.reset();
        }

        const bool compiled = shared != nullptr;
        if (compiled) {
            surface = std::move(shared->surface);
            fixture = std::move(shared->fixture);
            shared.reset();
        }

        Renderer3DFixture::SetUp();
        if (IsSkipped() || HasFatalFailure()) {
            return;
        }

        for (const Capabilities3D::Feature& feature : fixture->engine().getService<Renderer3D>().getCapabilities().features) {
            if (feature.kind == Degradation3D::Kind::PathTracing && feature.support.state != ViewEffect3D::Support::State::Supported) {
                GTEST_SKIP() << feature.support.reason;
            }
        }

        useLight();
        if (!compiled) {
            static_cast<void>(add(Primitives3D::box({}), {}));
            static_cast<void>(trace({.samples = 1, .denoise = false}, kCompileWait));
            world = std::make_shared<RenderWorld3D>();
            camera.pathTracing.reset();
        }
    }

    // A test that failed keeps its engine for itself, since what broke it could fail the tests after it too.
    void TearDown() override {
        if (fixture && !IsSkipped() && !HasFailure() && endScene()) {
            shared = std::make_unique<Shared>(Shared{.api = GetParam(), .surface = std::move(surface), .fixture = std::move(fixture)});
        }

        Renderer3DFixture::TearDown();
    }

    MeshInstance3D add(const MeshData3D& data, const Material3D::Options& options, const math::Mat4& transform = math::Mat4::identity()) {
        return world->add({.mesh = Mesh3D::create(fixture->engine().getGraphics(), data), .materials = {Material3D::create(options)}, .transform = transform});
    }

    // Draws the world in every frame until the image of the paths is done, and reads its light.
    [[nodiscard]] graphics::Device::TargetLight trace(const PathTracing3D& paths, std::chrono::minutes wait = kTraceWait) {
        camera.pathTracing = paths;
        core::Engine& engine = fixture->engine();
        // clang-format off
        engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& drawing) {
            drawing.getFrameComposer().beginCapture(target);
            drawing.getService<Renderer3D>().render(world, camera);
            drawing.getFrameComposer().endCapture();
        }));
        std::string reason;
        std::string reached = "no view";
        const auto isDone = [this, &engine, &reason, &reached] {
            const std::optional<PathTracing3D::Progress> progress = engine.getService<Renderer3D>().findPathTracing(world, camera);
            reason = progress ? progress->reason : "";
            if (progress) {
                reached = std::format("{}, {} of {} samples", core::EnumNames<PathTracing3D::State>::name(progress->state), progress->samples, progress->total);
            }

            return progress && (progress->state == PathTracing3D::State::Done || progress->state == PathTracing3D::State::Unsupported);
        };
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil(isDone, wait)) << "The image of the paths was never done: " << reached << ".";
        EXPECT_EQ(reason, "");
        return readTargetLight();
    }

    // Takes the path tracing off the camera that the scene of the paths draws through, and reads the light of its surfaces once the view shows them, since it shows the image of the paths until their programs compiled.
    [[nodiscard]] graphics::Device::TargetLight drawSurfaces() {
        camera.pathTracing.reset();
        const Renderer3D& renderer = fixture->engine().getService<Renderer3D>();
        fixture->frames(1);
        EXPECT_TRUE(fixture->frameUntil([this, &renderer] { return fixture->engine().isFrameComplete() && !renderer.isCapturing(); }, test::EngineFixture::kCompileTimeout)) << "The view never drew its surfaces.";
        fixture->frames(2);
        return readTargetLight();
    }

    [[nodiscard]] static math::Vec3 getLight(const graphics::Device::TargetLight& light, int x, int y) {
        const std::size_t first = (static_cast<std::size_t>(y) * static_cast<std::size_t>(light.width) + static_cast<std::size_t>(x)) * 4;
        return {light.values.at(first), light.values.at(first + 1), light.values.at(first + 2)};
    }

    [[nodiscard]] static float getDifference(math::Vec3 first, math::Vec3 second) {
        return std::max({std::abs(first.x - second.x), std::abs(first.y - second.y), std::abs(first.z - second.z)});
    }

    // The mean light of a square of the view.
    [[nodiscard]] static math::Vec3 getMean(const graphics::Device::TargetLight& light, int left, int top, int side) {
        math::Vec3 sum;
        for (int y = top; y < top + side; ++y) {
            for (int x = left; x < left + side; ++x) {
                sum = sum + getLight(light, x, y);
            }
        }

        return sum * (1.0F / static_cast<float>(side * side));
    }

    // Expects both images to hold the same colors away from the edges of the surfaces, which the paths of a pixel blend and the raster cuts.
    static void expectSameSurfaces(const graphics::Device::TargetLight& traced, const graphics::Device::TargetLight& drawn, std::string_view what) {
        int compared = 0;
        int different = 0;
        for (int y = 1; y < kSize - 1; ++y) {
            for (int x = 1; x < kSize - 1; ++x) {
                bool even = true;
                for (int side = 0; side < 9; ++side) {
                    even = even && getDifference(getLight(drawn, x, y), getLight(drawn, x - 1 + side % 3, y - 1 + side / 3)) < 1e-3F;
                }

                if (even) {
                    ++compared;
                    different += getDifference(getLight(traced, x, y), getLight(drawn, x, y)) > 0.01F ? 1 : 0;
                }
            }
        }

        EXPECT_GT(compared, kSize * kSize / 2) << what;
        EXPECT_EQ(different, 0) << what;
    }

  private:
    // Replaces the scene, which draws what the test holds, with an empty one, and returns whether that one drew.
    [[nodiscard]] bool endScene() {
        const auto empty = std::make_shared<test::DrawingScene>([](core::Engine&) {}, 1);
        core::Engine& engine = fixture->engine();
        engine.getService<core::SceneManager>().replace(empty);
        return fixture->frameUntil([&engine, &empty] { return empty->hasDrawnItsFrames(engine); });
    }

    static inline std::unique_ptr<Shared> shared;
};

// Unlit surfaces show in the traced view where the raster draws them, through a camera that leans, one without perspective and one whose edges differ, and a surface that only the raster draws hides behind and in front of them by the same depth.
TEST_P(GpuPathTracer3DTest, ShowsTheSurfacesWhereTheRasterDrawsThem) {
    camera.clearColor = {0.1F, 0.2F, 0.4F, 1.0F};
    camera.position = {1.0F, 1.2F, 4.0F};
    camera.rotation = math::Quat::lookRotation(camera.position * -1.0F, math::Vec3::up());
    static_cast<void>(add(Primitives3D::box({}), {.model = Material3D::Model::Unlit, .baseColor = {0.9F, 0.2F, 0.1F, 1.0F}}, placedAt({-0.7F, 0.0F, 0.0F})));
    static_cast<void>(add(Primitives3D::sphere({.radius = 0.6F}), {.model = Material3D::Model::Unlit, .baseColor = {0.2F, 0.8F, 0.3F, 1.0F}}, placedAt({0.6F, 0.3F, -0.5F})));
    static_cast<void>(add(Primitives3D::box({.size = {2.4F, 0.3F, 0.3F}}), {.model = Material3D::Model::Normal}, placedAt({0.0F, 0.1F, 0.0F})));

    expectSameSurfaces(trace({.samples = 4, .denoise = false}), drawSurfaces(), "The perspective");

    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    expectSameSurfaces(trace({.samples = 4, .denoise = false}), drawSurfaces(), "The orthographic view");

    camera.projection = Camera3D::Projection::Frustum;
    camera.edges = {.left = -0.7F, .right = 0.3F, .bottom = -0.4F, .top = 0.6F};
    expectSameSurfaces(trace({.samples = 4, .denoise = false}), drawSurfaces(), "The frustum");
}

// A texture projected on the planes of the world or of a mesh shows on every side of a box as the raster shows it, also on a mirrored box in a world whose origin moved.
TEST_P(GpuPathTracer3DTest, ProjectsTexturesAsTheRasterDoes) {
    constexpr int kSide = 64;
    graphics::Image image(kSide, kSide);
    for (int y = 0; y < kSide; ++y) {
        for (int x = 0; x < kSide; ++x) {
            image.setPixel(x, y, {x < kSide / 2 ? 0.9F : 0.1F, y < kSide / 2 ? 0.8F : 0.2F, 0.5F, 1.0F});
        }
    }

    graphics::Texture::Options options{.filter = graphics::Texture::Filter::Linear, .mipmaps = false, .colorSpace = graphics::Texture::ColorSpace::Srgb};
    options.setWrap(graphics::Texture::Wrap::Repeat);
    const graphics::Texture quarters = fixture->engine().getGraphics().createTexture(image, options);
    for (const Material3D::Projection projection : {Material3D::Projection::World, Material3D::Projection::Object}) {
        SCOPED_TRACE(core::EnumNames<Material3D::Projection>::name(projection));
        for (const float side : {1.0F, -1.0F}) {
            world = std::make_shared<RenderWorld3D>();
            world->setOrigin(side > 0.0F ? math::DVec3{} : math::DVec3{413.3, 27.9, -1360.1});
            camera.position = {side * 1.6F, side * 1.8F, side * 2.6F};
            camera.rotation = math::Quat::lookRotation(camera.position * -1.0F, math::Vec3::up());
            static_cast<void>(add(Primitives3D::box({.size = {2.0F, 2.0F, 2.0F}}), {.model = Material3D::Model::Unlit, .baseColorTexture = quarters, .projection = projection, .projectionScale = 0.45F}, math::Mat4::compose({}, math::Quat::identity(), {side, 1.0F, 1.0F})));
            expectSameSurfaces(trace({.samples = 4, .denoise = false}), drawSurfaces(), side > 0.0F ? "The front, the right and the top" : "The back, the left and the bottom");
        }
    }
}

// The fog of the view lies over the image of the paths and its background as over the surfaces that the view draws, by the distance and the height of each point.
TEST_P(GpuPathTracer3DTest, LaysTheFogOfTheViewOverTheImage) {
    camera.clearColor = {0.1F, 0.2F, 0.4F, 1.0F};
    camera.position = {1.0F, 1.2F, 4.0F};
    camera.rotation = math::Quat::lookRotation(camera.position * -1.0F, math::Vec3::up());
    camera.fog = lighting3d::Fog3D::create({.color = {0.8F, 0.7F, 0.3F, 1.0F}, .density = 0.2F, .heightFalloff = 0.5F, .backgroundOpacity = 0.5F});
    static_cast<void>(add(Primitives3D::box({}), {.model = Material3D::Model::Unlit, .baseColor = {0.9F, 0.2F, 0.1F, 1.0F}}, placedAt({-0.7F, 0.0F, 0.0F})));
    static_cast<void>(add(Primitives3D::sphere({.radius = 0.6F}), {.model = Material3D::Model::Unlit, .baseColor = {0.2F, 0.8F, 0.3F, 1.0F}}, placedAt({0.6F, 0.3F, -0.5F})));

    expectSameSurfaces(trace({.samples = 4, .denoise = false}), drawSurfaces(), "The perspective");

    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 4.0F;
    expectSameSurfaces(trace({.samples = 4, .denoise = false}), drawSurfaces(), "The orthographic view");
}

// A white matte ball, a white metal one and a white glossy one send back all the light of an even sky, so none shows before it.
TEST_P(GpuPathTracer3DTest, KeepsTheLightOfAnEvenSky) {
    struct Ball {
        std::string_view name;
        Material3D::Options material;
        math::Vec3 position;
        std::array<int, 2> corner;
    };

    const std::array<Ball, 3> balls{{
        {"The matte ball", {.roughness = 1.0F, .specular = 0.0F}, {-1.1F, 0.9F, 0.0F}, {12, 14}},
        {"The metal ball", {.metallic = 1.0F, .roughness = 0.4F}, {1.1F, 0.9F, 0.0F}, {42, 14}},
        {"The glossy ball", {.roughness = 0.4F}, {0.0F, -1.0F, 0.0F}, {27, 41}},
    }};
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .color = math::Color::white(), .resolution = 16}));
    camera.clear = Camera3D::Clear::Environment;
    for (const Ball& ball : balls) {
        static_cast<void>(add(Primitives3D::sphere({.radius = 0.8F, .widthSegments = 64, .heightSegments = 32}), ball.material, placedAt(ball.position)));
    }

    const graphics::Device::TargetLight light = trace({.samples = 256, .denoise = false});
    const float sky = getLight(light, 2, 61).x;
    ASSERT_GT(sky, 0.0F);
    for (const Ball& ball : balls) {
        EXPECT_NEAR(getMean(light, ball.corner[0], ball.corner[1], 10).x / sky, 1.0F, 0.02F) << ball.name;
    }
}

// Every point of a closed room whose walls glow evenly holds the light of the walls and of each of the reflections that the paths follow, and a capture of the room waits for all of it.
TEST_P(GpuPathTracer3DTest, SumsTheReflectionsInAClosedRoom) {
    constexpr float kGlow = 0.2F;
    camera.position = {};
    camera.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    const math::Color half = math::Color::fromLinear({0.5F, 0.5F, 0.5F, 1.0F});
    const math::Color glow = math::Color::fromLinear({kGlow, kGlow, kGlow, 1.0F});
    static_cast<void>(add(Primitives3D::box({.size = {4.0F, 4.0F, 4.0F}, .inward = true}), {.baseColor = half, .roughness = 1.0F, .emissiveColor = glow, .specular = 0.0F}));

    for (const auto& [bounces, share] : {std::pair{1, 1.5F}, std::pair{3, 1.875F}, std::pair{16, 2.0F}}) {
        const graphics::Device::TargetLight light = trace({.samples = 64, .bounces = bounces, .denoise = false});
        EXPECT_NEAR(getMean(light, 0, 0, kSize).x, kGlow * share, kGlow * share * 0.01F) << bounces;
    }

    std::optional<Renderer3D::Capture> captured;
    std::string failure;
    const core::LifetimeSource capturing;
    camera.pathTracing = PathTracing3D{.samples = 64, .bounces = 3};
    // clang-format off
    fixture->engine().getService<Renderer3D>().capture(world, camera, {.width = 64, .height = 64}, [&captured, &failure](core::Result<Renderer3D::Capture> capture) {
        if (capture.isOk()) {
            captured = std::move(capture).getValue();
        } else {
            failure = capture.getFailure().message;
        }
    }, capturing.getLifetime());
    // clang-format on
    ASSERT_TRUE(fixture->frameUntil([&captured, &failure] { return captured || !failure.empty(); }, kTraceWait));
    ASSERT_TRUE(captured) << failure;
    EXPECT_NEAR(captured->image.getPixel(20, 40).r, kGlow * 1.875F, 0.01F);
}

// The light of a lamp takes the color of a thin pane of glass whichever side of the pane faces the lamp. The pane reflects nothing, since the image of the lamp in it takes no color.
TEST_P(GpuPathTracer3DTest, TintsTheLightOfALampThroughEitherSideOfAPane) {
    std::array<math::Vec3, 2> seen{};
    camera.position = {0.0F, 0.0F, 3.0F};
    for (std::size_t side = 0; side < seen.size(); ++side) {
        world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = makeQuad(8.0F), .materials = {Material3D::create({.roughness = 1.0F, .specular = 0.0F})}}));
        const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), side == 0 ? 0.0F : math::Math::kPi);
        const Material3D glass = Material3D::create({.baseColor = {1.0F, 0.5F, 0.2F, 1.0F}, .roughness = 0.0F, .transmission = 1.0F, .specular = 0.0F, .doubleSided = true});
        static_cast<void>(world->add({.mesh = makeQuad(2.0F), .materials = {glass}, .transform = placedAt({0.0F, 0.0F, 1.0F}, turn)}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Point, .intensity = 8.0F, .position = {0.0F, 0.0F, 2.0F}, .castsShadows = true}));
        seen[side] = getMean(trace({.samples = 64, .bounces = 1, .denoise = false}), 24, 24, 16);
    }

    ASSERT_GT(seen[0].x, 0.01F);
    EXPECT_NEAR(seen[1].x, seen[0].x, seen[0].x * 0.03F);
    EXPECT_NEAR(seen[1].y, seen[0].y, seen[0].x * 0.03F);
    EXPECT_NEAR(seen[1].z, seen[0].z, seen[0].x * 0.03F);
    EXPECT_LT(seen[0].y, seen[0].x * 0.1F) << "The light crosses the pane on its way to the wall and again on its way to the eye.";
}

// Each type of light gives a matte wall the light that the raster gives it, and shines through nothing.
TEST_P(GpuPathTracer3DTest, LightsAMatteWallAsTheRasterDoes) {
    using Light = lighting3d::Light3D;
    const std::array<Light, 5> lights{{
        {.type = Light::Type::Directional, .intensity = 2.0F, .direction = {0.5F, -0.4F, -1.0F}},
        {.type = Light::Type::Point, .intensity = 3.0F, .position = {0.5F, 0.3F, 1.5F}},
        {.type = Light::Type::Spot, .intensity = 4.0F, .position = {-0.5F, 0.5F, 2.0F}, .direction = {0.2F, -0.2F, -1.0F}, .innerConeAngle = 0.4F, .outerConeAngle = 0.8F},
        {.type = Light::Type::Rectangle, .intensity = 2.0F, .position = {0.0F, 0.4F, 1.5F}, .direction = {0.0F, 0.0F, -1.0F}, .size = {1.2F, 0.6F}},
        {.type = Light::Type::Disk, .intensity = 2.0F, .position = {0.3F, -0.4F, 1.5F}, .direction = {0.0F, 0.0F, -1.0F}, .size = {1.0F, 1.0F}},
    }};
    camera.position.z = 3.0F;
    static_cast<void>(world->add({.mesh = makeQuad(8.0F), .materials = {Material3D::create({.roughness = 1.0F, .specular = 0.0F})}}));
    for (const Light& light : lights) {
        SCOPED_TRACE(core::EnumNames<Light::Type>::name(light.type));
        const LightInstance3D lit = world->addLight(light);
        const graphics::Device::TargetLight traced = trace({.samples = 256, .denoise = false});
        const graphics::Device::TargetLight drawn = drawSurfaces();
        for (int block = 0; block < 16; ++block) {
            const int left = block % 4 * 16;
            const int top = block / 4 * 16;
            const float expected = getMean(drawn, left, top, 16).x;
            EXPECT_NEAR(getMean(traced, left, top, 16).x, expected, 0.003F + expected * 0.03F) << left << ", " << top;
        }

        world->removeLight(lit);
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuPathTracer3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuPathTracer3DTest);

} // namespace haylen::graphics3d
