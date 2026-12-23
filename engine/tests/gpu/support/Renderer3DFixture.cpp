#include "gpu/support/Renderer3DFixture.hpp"

#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "gpu/support/GpuFixture.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "support/DrawingScene.hpp"

namespace haylen::test {

void Renderer3DFixture::SetUp() {
    if (GetParam() == gpu::Api::None) {
        FAIL() << "The variable \"HAYLEN_TEST_GRAPHICS_API\" names no graphics API.";
    }

    errors = std::make_unique<LoggedErrors>();
    try {
        startEngine();
    } catch (const std::runtime_error& error) {
        if (GpuFixture::isApiRequired()) {
            FAIL() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\", which \"HAYLEN_TEST_GRAPHICS_API\" names, cannot start on this machine: " << error.what();
        }

        GTEST_SKIP() << "The device of \"" << core::EnumNames<gpu::Api>::name(GetParam()) << "\" cannot start on this machine: " << error.what();
    }

    const gpu::Device::FormatSupport& halves = fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(gpu::Device::PixelFormat::Rgba16Float);
    if (!halves.render || !halves.blend || !halves.filter) {
        GTEST_SKIP() << "The device draws, blends or filters no half floats, which the views of these cases of 3D keep their light in.";
    }

    camera.position = {0.0F, 0.0F, 4.0F};
    camera.clearColor = math::Color::black();
    camera.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    camera.samples = 1;
    camera.post.toneMapping = "none";
}

// The world, the meshes and the engine with its device go before the surface they draw into.
void Renderer3DFixture::TearDown() {
    world.reset();
    target = {};
    fixture.reset();
    surface.reset();

    if (errors && !IsSkipped()) {
        errors->reportAsFailures();
    }
}

void Renderer3DFixture::startEngine() {
    // clang-format off
    const auto makeDevice = [this]() -> std::unique_ptr<gpu::Device> {
        return GpuFixture::makeDevice(GetParam(), surface);
    };
    // clang-format on
    fixture = std::make_unique<EngineFixture>(std::map<std::string, std::string>{}, nullptr, EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture->readShaders3D());
    useSize(kSize);
}

void Renderer3DFixture::restartEngine() {
    world = std::make_shared<graphics3d::RenderWorld3D>();
    target = {};
    fixture.reset();
    surface.reset();
    startEngine();
}

void Renderer3DFixture::useSize(int side) {
    target = fixture->engine().getGraphics().createRenderTarget(side, side);
}

void Renderer3DFixture::useLight() {
    target = fixture->engine().getGraphics().createRenderTarget(kSize, kSize, {}, {.colors = {gpu::Device::PixelFormat::Rgba16Float}});
    camera.outputColorSpace = graphics::Texture::ColorSpace::Linear;
}

bool Renderer3DFixture::castsShadows() const {
    return fixture->engine().getGraphics().getGpu().getCapabilities().depthReadsBesideComparisons;
}

bool Renderer3DFixture::samplesViewDepth() {
    const graphics3d::Renderer3D& renderer = fixture->engine().getService<graphics3d::Renderer3D>();
    return fixture->engine().getGraphics().getGpu().getCapabilities().getFormat(renderer.getDepthFormat()).sample;
}

graphics3d::Mesh3D Renderer3DFixture::makeQuad(float side) {
    const float half = side * 0.5F;
    graphics3d::MeshData3D data;
    data.positions = {{-half, -half, 0.0F}, {half, -half, 0.0F}, {half, half, 0.0F}, {-half, half, 0.0F}};
    data.normals.assign(4, {0.0F, 0.0F, 1.0F});
    data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
    data.indices = {0, 1, 2, 0, 2, 3};
    return graphics3d::Mesh3D::create(fixture->engine().getGraphics(), data);
}

math::Mat4 Renderer3DFixture::placedAt(math::Vec3 position, math::Quat rotation, float scale) {
    return math::Mat4::compose(position, rotation, {scale, scale, scale});
}

void Renderer3DFixture::drawFrames(int frames) {
    // clang-format off
    const auto scene = std::make_shared<DrawingScene>([this](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
        engine.getFrameComposer().endCapture();
    }, frames);
    // clang-format on
    fixture->engine().getService<core::SceneManager>().replace(scene);
    EXPECT_TRUE(fixture->frameUntil([this, &scene] { return scene->hasDrawnItsFrames(fixture->engine()); })) << "The scene never drew its frames.";
}

graphics::Image Renderer3DFixture::readScene(int frame) {
    drawFrames(frame);
    return readTarget(target);
}

graphics::Image Renderer3DFixture::readTarget(const graphics::RenderTarget& source) {
    std::optional<graphics::Image> image;
    std::string failure;
    bool done = false;
    // The read ends with this call, so a read that the wait gave up on never writes into it later.
    const core::LifetimeSource reading;
    // clang-format off
    fixture->engine().getGraphics().readTarget(source, [&](std::optional<graphics::Image> read, const std::string& error) {
        image = std::move(read);
        failure = error;
        done = true;
    }, reading.getLifetime());
    // clang-format on
    EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the render target never finished.";
    if (!image) {
        ADD_FAILURE() << failure;
        return graphics::Image(1, 1, math::Color::transparent());
    }

    return std::move(*image);
}

graphics::Device::TargetLight Renderer3DFixture::readLight(int frame) {
    drawFrames(frame);

    std::optional<graphics::Device::TargetLight> light;
    std::string failure;
    bool done = false;
    const core::LifetimeSource reading;
    // clang-format off
    fixture->engine().getGraphics().readTargetLight(target, [&](std::optional<graphics::Device::TargetLight> read, const std::string& error) {
        light = std::move(read);
        failure = error;
        done = true;
    }, reading.getLifetime());
    // clang-format on
    EXPECT_TRUE(fixture->frameUntil([&done] { return done; })) << "The read of the light of the scene never finished.";
    if (!light) {
        ADD_FAILURE() << failure;
        return {};
    }

    return std::move(*light);
}

} // namespace haylen::test
