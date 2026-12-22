#include <gtest/gtest.h>

#include <algorithm>
#include <memory>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The render state of materials: how their blended light lays over what lies behind it, their test and bias of depth, the channels they write and their order.
class RenderState3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 6.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    void addBox(const Material3D& material) {
        const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
        static_cast<void>(world->add({.mesh = box, .materials = {material}}));
    }

    // The instances that the draws of the frame that the device committed last drew.
    [[nodiscard]] int countInstances() {
        int instances = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            instances += pass.instances;
        }

        return instances;
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A surface that writes no channel applies a pipeline that writes none, while it still draws.
TEST_F(RenderState3DTest, WritesOnlyTheChannelsOfItsMaterial) {
    addBox(Material3D::create({.colorWrite = {.red = false, .green = false, .blue = false, .alpha = false}}));
    fixture.frames(1);

    const gpu::NullDevice::FrameRecord& frame = fixture.device().getGpu().getLastFrame();
    const bool writesNone = std::ranges::any_of(frame.passes, [](const gpu::NullDevice::PassRecord& pass) { return std::ranges::find(pass.masks, gpu::Device::ColorMask::None) != pass.masks.end(); });
    EXPECT_TRUE(writesNone);
    EXPECT_EQ(countInstances(), 1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Every blend, every test of depth, a bias of depth, flat shading and a dither make pipelines that the device takes, and their surfaces draw.
TEST_F(RenderState3DTest, DrawsEveryBlendAndTestOfDepth) {
    using Blend = Material3D::Blend;
    using Test = Material3D::DepthTest;
    for (const Blend blend : {Blend::Normal, Blend::Additive, Blend::Subtractive, Blend::Multiply, Blend::Premultiplied, Blend::Custom}) {
        addBox(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .blend = blend, .blendEquation = {.colorOperation = gpu::Device::BlendOperation::Maximum}, .renderOrder = static_cast<int>(blend)}));
    }

    for (const Test test : {Test::Nearer, Test::NearerOrEqual, Test::Equal, Test::Farther, Test::FartherOrEqual, Test::NotEqual, Test::Always, Test::Never}) {
        addBox(Material3D::create({.depthTest = test, .depthBias = 2.0F, .depthBiasSlope = 1.0F, .flatShading = true, .dither = true}));
    }

    fixture.frames(1);
    EXPECT_GE(countInstances(), 14);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

} // namespace haylen::graphics3d
