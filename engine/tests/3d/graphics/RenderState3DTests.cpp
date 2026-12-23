#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The render state of materials: how their blended light lays over what lies behind it, their test and bias of depth, the channels they write, their stencil and their order.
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

    // How many times the passes of the frame that the device committed last changed their pipeline.
    [[nodiscard]] std::size_t countPipelines() {
        std::size_t pipelines = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            pipelines += pass.masks.size();
        }

        return pipelines;
    }

    // The references of the stencil that the passes of the frame that the device committed last applied, in their order.
    [[nodiscard]] std::vector<std::uint8_t> getStencilReferences() {
        std::vector<std::uint8_t> references;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            references.insert(references.end(), pass.stencilReferences.begin(), pass.stencilReferences.end());
        }

        return references;
    }

    // The stencil of a surface that marks the pixels it covers with the reference.
    [[nodiscard]] static Material3D::Stencil marking(std::uint8_t reference) {
        return {.front = {.pass = gpu::Device::StencilOperation::Replace}, .reference = reference};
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
    EXPECT_EQ(frame.passes[0].instances, 1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Every blend, every test of depth, a bias of depth, flat shading and a dither make pipelines that the device takes, and their surfaces draw.
TEST_F(RenderState3DTest, DrawsEveryBlendAndTestOfDepth) {
    using Blend = Material3D::Blend;
    using DepthTest = Material3D::DepthTest;
    for (const Blend blend : {Blend::Normal, Blend::Additive, Blend::Subtractive, Blend::Multiply, Blend::Premultiplied, Blend::Custom}) {
        addBox(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .blend = blend, .blendEquation = {.colorOperation = gpu::Device::BlendOperation::Maximum}, .renderOrder = static_cast<int>(blend)}));
    }

    for (const DepthTest test : {DepthTest::Nearer, DepthTest::NearerOrEqual, DepthTest::Equal, DepthTest::Farther, DepthTest::FartherOrEqual, DepthTest::NotEqual, DepthTest::Always, DepthTest::Never}) {
        addBox(Material3D::create({.depthTest = test, .depthBias = 2.0F, .depthBiasSlope = 1.0F, .flatShading = true, .dither = true}));
    }

    fixture.frames(1);
    EXPECT_GE(countInstances(), 14);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Each surface compares its stencil with its own reference, surfaces whose stencils differ only in the reference share a pipeline, and a view without such a surface applies none.
TEST_F(RenderState3DTest, AppliesTheReferenceOfTheStencilOfEachMaterial) {
    addBox(Material3D::create());
    fixture.frames(1);
    EXPECT_TRUE(getStencilReferences().empty());

    addBox(Material3D::create({.stencil = marking(7), .renderOrder = 1}));
    fixture.frames(1);
    EXPECT_EQ(getStencilReferences(), std::vector<std::uint8_t>{7});
    const std::size_t pipelines = countPipelines();

    addBox(Material3D::create({.stencil = marking(9), .renderOrder = 2}));
    fixture.frames(1);
    EXPECT_EQ(getStencilReferences(), (std::vector<std::uint8_t>{7, 9}));
    EXPECT_EQ(countPipelines(), pipelines);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A stencil draws in every pass of a view that a surface joins, with a prepass of depth, a contour, several samples, images of the surfaces, antialiasing that keeps the frame before and each way to lay blended surfaces, and the device takes every pipeline and pass of them.
TEST_F(RenderState3DTest, TestsTheStencilInEveryPassOfAView) {
    const Material3D::Stencil masked{.front = {.compare = gpu::Device::CompareFunction::NotEqual}, .back = gpu::Device::StencilFace{.compare = gpu::Device::CompareFunction::Equal, .depthFail = gpu::Device::StencilOperation::Invert}, .reference = 3, .readMask = 0x0F, .writeMask = 0xF0};
    addBox(Material3D::create());
    addBox(Material3D::create({.stencil = marking(3), .contourWidth = 0.02F}));
    addBox(Material3D::create({.alphaMode = Material3D::AlphaMode::Mask, .stencil = masked}));
    addBox(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .stencil = masked}));
    addBox(Material3D::create({.alphaMode = Material3D::AlphaMode::Blend, .depthWrite = Material3D::DepthWrite::Always, .stencil = masked}));
    addBox(Material3D::create({.stencil = masked, .transmission = 1.0F}));

    camera.depthPrepass = true;
    camera.effects = {"ambientOcclusion"};
    for (const Camera3D::Transparency transparency : {Camera3D::Transparency::Sorted, Camera3D::Transparency::Weighted}) {
        for (const std::string& antialiasing : {std::string(), std::string("temporal")}) {
            for (const int samples : {1, 4}) {
                camera.transparency = transparency;
                camera.antialiasing = antialiasing;
                camera.samples = samples;
                fixture.frames(3);

                const std::vector<std::uint8_t> references = getStencilReferences();
                EXPECT_NE(std::ranges::find(references, 3), references.end()) << "The view with " << samples << " samples and the antialiasing \"" << antialiasing << "\" tested no stencil.";
                ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
            }
        }
    }
}

// A view keeps the stencil beside its depth from one frame to the next, so a frame that repeats allocates what a frame without a view does.
TEST_F(RenderState3DTest, DrawsAStencilOfAFrameThatRepeatsWithoutAllocating) {
    addBox(Material3D::create({.stencil = marking(5)}));
    addBox(Material3D::create({.stencil = marking(6)}));
    fixture.frames(5);
    const test::AllocationTracker drawn;
    fixture.frames(10);
    const std::size_t stenciled = drawn.getTotal();
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
    // clang-format on
    fixture.frames(5);
    const test::AllocationTracker empty;
    fixture.frames(10);
    EXPECT_EQ(stenciled, empty.getTotal());
}

} // namespace haylen::graphics3d
