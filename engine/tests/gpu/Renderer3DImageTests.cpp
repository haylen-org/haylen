#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "gpu/DeviceFactory.hpp"
#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/plugins/Graphics2DPlugin.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::gpu {

// Draws render worlds with the 3D renderer of a real engine on the device of each graphics API, through a capture into a render target, and reads its pixels back: depth, indices of 16 and 32 bits, blending, the light of the clear color through the output of a view and 2D drawn over 3D.
class GpuRenderer3DTest : public ::testing::TestWithParam<Device::Api> {
  protected:
    static constexpr int kSize = 64;

    // The difference in 255ths that a channel may take.
    static constexpr float kTolerance = 3.0F / 255.0F;

    void SetUp() override {
        if (GetParam() == Device::Api::None) {
            FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
        }

        errors = std::make_unique<test::LoggedErrors>();

        // clang-format off
        const auto makeDevice = [this]() -> std::unique_ptr<Device> {
            return test::GpuFixture::makeDevice(GetParam(), surface);
        };
        // clang-format on
        try {
            fixture = std::make_unique<test::EngineFixture>(std::map<std::string, std::string>{}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
        } catch (const std::runtime_error& error) {
            if (test::GpuFixture::isApiRequired()) {
                FAIL() << "The device of \"" << DeviceFactory::getApiName(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
            }

            GTEST_SKIP() << "The device of \"" << DeviceFactory::getApiName(GetParam()) << "\" cannot start on this machine: " << error.what();
        }

        target = fixture->engine().getGraphics().createRenderTarget(kSize, kSize);
        camera.position = {0.0F, 0.0F, 4.0F};
        camera.clearColor = math::Color::black();
    }

    // The world, the meshes and the engine with its device go before the surface they draw into.
    void TearDown() override {
        world.reset();
        triangle = {};
        target = {};
        fixture.reset();
        surface.reset();

        if (errors && !IsSkipped()) {
            errors->reportAsFailures();
        }
    }

    // A triangle that covers the middle of the view from the camera at 4 meters, with indices of the size the options name.
    [[nodiscard]] graphics3d::Mesh3D makeTriangle(std::optional<Device::IndexType> indexType = std::nullopt) {
        graphics3d::MeshData3D data;
        data.positions = {{-2.0F, -2.0F, 0.0F}, {2.0F, -2.0F, 0.0F}, {0.0F, 2.0F, 0.0F}};
        data.indices = {0, 1, 2};
        return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data, {.indexType = indexType});
    }

    void addAt(const graphics3d::Mesh3D& mesh, float z, math::Color color, graphics3d::Material3D::AlphaMode mode = graphics3d::Material3D::AlphaMode::Opaque) {
        const graphics3d::Material3D material = graphics3d::Material3D::create({.baseColor = color, .alphaMode = mode});
        static_cast<void>(world->add({.mesh = mesh, .materials = {material}, .transform = math::Mat4::compose({0.0F, 0.0F, z}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    }

    // Draws the world through the camera into the target in one frame of the engine, with the 2D of `overlay` after it, and reads the target back.
    [[nodiscard]] graphics::Image readScene(std::function<void(graphics2d::Renderer2D&)> overlay = {}) {
        // clang-format off
        fixture->engine().getScenes().replace(std::make_shared<test::DrawingScene>([this, overlay](core::Engine& engine) {
            engine.getFrameComposer().beginCapture(target);
            engine.getPlugin<haylen::plugins::Graphics3DPlugin>().getRenderer().render(world, camera);
            if (overlay) {
                overlay(engine.getPlugin<haylen::plugins::Graphics2DPlugin>().getRenderer());
            }

            engine.getFrameComposer().endCapture();
        }));
        // clang-format on
        fixture->frames(2);

        std::optional<graphics::Image> image;
        std::string failure;
        bool done = false;
        // clang-format off
        fixture->engine().getGraphics().readTarget(target, [&](std::optional<graphics::Image> read, const std::string& error) {
            image = std::move(read);
            failure = error;
            done = true;
        });
        // clang-format on
        EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the scene never finished.";
        if (!image) {
            ADD_FAILURE() << failure;
            return graphics::Image(1, 1, math::Color::transparent());
        }

        return std::move(*image);
    }

    static void expectColor(const graphics::Image& image, int x, int y, math::Color expected) {
        const math::Color actual = image.getPixel(x, y);
        EXPECT_NEAR(actual.r, expected.r, kTolerance) << "at " << x << ", " << y;
        EXPECT_NEAR(actual.g, expected.g, kTolerance) << "at " << x << ", " << y;
        EXPECT_NEAR(actual.b, expected.b, kTolerance) << "at " << x << ", " << y;
    }

    std::unique_ptr<test::LoggedErrors> errors;
    std::unique_ptr<test::OffscreenSurface> surface;
    std::unique_ptr<test::EngineFixture> fixture;
    graphics::RenderTarget target;
    graphics3d::Camera3D camera;
    graphics3d::Mesh3D triangle;
    std::shared_ptr<graphics3d::RenderWorld3D> world = std::make_shared<graphics3d::RenderWorld3D>();
};

// The near triangle hides the far one whatever order they were added in, with the depth that each graphics API clears and compares.
TEST_P(GpuRenderer3DTest, HidesFarSurfacesBehindNearOnes) {
    triangle = makeTriangle();
    addAt(triangle, -2.0F, math::Color::fromHex(0x00FF00FFU));
    addAt(triangle, 0.0F, math::Color::fromHex(0xFF0000FFU));
    addAt(triangle, -1.0F, math::Color::fromHex(0x0000FFFFU));
    const graphics::Image image = readScene();

    expectColor(image, kSize / 2, kSize / 2, math::Color::fromHex(0xFF0000FFU));
    expectColor(image, 1, 1, math::Color::black());
}

TEST_P(GpuRenderer3DTest, DrawsIndicesOf16And32BitsAlike) {
    const graphics3d::Mesh3D narrow = makeTriangle(Device::IndexType::UInt16);
    const graphics3d::Mesh3D wide = makeTriangle(Device::IndexType::UInt32);
    addAt(narrow, 0.0F, math::Color::fromHex(0xE8A33DFFU));
    const graphics::Image first = readScene();
    world = std::make_shared<graphics3d::RenderWorld3D>();
    addAt(wide, 0.0F, math::Color::fromHex(0xE8A33DFFU));
    const graphics::Image second = readScene();

    expectColor(first, kSize / 2, kSize / 2, math::Color::fromHex(0xE8A33DFFU));
    for (int y = 0; y < kSize; y += 3) {
        for (int x = 0; x < kSize; x += 3) {
            expectColor(second, x, y, first.getPixel(x, y));
        }
    }
}

// The clear color and the base colors are sRGB, which a view draws in linear light and its output turns back, so they reach the target as they were, and a blended surface mixes in linear light.
TEST_P(GpuRenderer3DTest, KeepsTheColorsOfTheAppThroughLinearLight) {
    camera.clearColor = math::Color::fromHex(0x336699FFU);
    triangle = makeTriangle();
    addAt(triangle, -1.0F, math::Color::fromHex(0xFF0000FFU));
    addAt(triangle, 0.0F, math::Color{.r = 0.0F, .g = 0.0F, .b = 1.0F, .a = 0.5F}, graphics3d::Material3D::AlphaMode::Blend);
    const graphics::Image image = readScene();

    expectColor(image, 1, 1, math::Color::fromHex(0x336699FFU));
    const math::Color mixed = math::Color::fromLinear({.r = 0.5F, .g = 0.0F, .b = 0.5F, .a = 1.0F});
    expectColor(image, kSize / 2, kSize / 2, mixed);
}

// A canvas of 2D with a higher order than a view lands over it, and one with a lower order lies under the view, which covers its area.
TEST_P(GpuRenderer3DTest, OrdersTwoDimensionsWithThree) {
    triangle = makeTriangle();
    addAt(triangle, 0.0F, math::Color::fromHex(0xFF0000FFU));
    for (const int order : {1, -1}) {
        // clang-format off
        const graphics::Image image = readScene([order](graphics2d::Renderer2D& renderer) {
            renderer.beginScreen({.order = order});
            renderer.drawRect({-10000.0F, -10000.0F, 20000.0F, 20000.0F}, math::Color::white());
        });
        // clang-format on
        expectColor(image, kSize / 2, kSize / 2, order > 0 ? math::Color::white() : math::Color::fromHex(0xFF0000FFU));
    }
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuRenderer3DTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);
GTEST_ALLOW_UNINSTANTIATED_PARAMETERIZED_TEST(GpuRenderer3DTest);

} // namespace haylen::gpu
