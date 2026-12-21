#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/LogListener.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The masks of the post chain of a camera, which limit an effect to the pixels of the instances of some layers and stencil.
class PostMasks3DTest : public ::testing::Test {
  protected:
    // Three boxes side by side: one of layer 1, one of layer 2 and one of layer 2 with the stencil 1.
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 6.0F};
        const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
        static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .transform = math::Mat4::compose({-2.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .layers = 1}));
        static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .layers = 2}));
        stenciled = world->add({.mesh = box, .materials = {Material3D::create()}, .transform = math::Mat4::compose({2.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}), .layers = 2, .stencil = 1});
        fixture.package().setFile("content/shaders/post-scanlines.shader", test::MaterialShaders::postScanlines());
        const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/post-scanlines.shader");
        display = getRenderer().addPostEffect("scanlines", std::make_shared<PostMaterial3D>(fixture.engine().getGraphics(), PostMaterial3D::Options{.shader = shader}));
        output = getRenderer().addPostEffect("palette", std::make_shared<PostMaterial3D>(fixture.engine().getGraphics(), PostMaterial3D::Options{.shader = shader, .stage = PostEffect3D::Stage::Output}));
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<graphics3d::Graphics3DPlugin>().getRenderer().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Graphics3DPlugin>().getRenderer();
    }

    // The passes and the draws of the frame that the device committed last.
    [[nodiscard]] std::size_t countPasses() {
        return fixture.device().getGpu().getLastFrame().passes.size();
    }

    [[nodiscard]] int countDraws() {
        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            draws += pass.draws;
        }

        return draws;
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    MeshInstance3D stenciled;
    core::Connection display;
    core::Connection output;
};

// A masked effect draws its mask once, with the instances that its layers and stencil cover, and mixes its result with its input in a pass of its own. The mask reads the depth of the G-buffer, so the view also draws its G-buffer, a pass that draws the three boxes.
TEST_F(PostMasks3DTest, DrawsTheInstancesOfItsLayersAndStencilIntoItsMask) {
    camera.post.effects = {{"scanlines"}};
    fixture.frames(1);
    const std::size_t passes = countPasses();
    const int draws = countDraws();

    camera.post.effects = {{.name = "scanlines", .mask = Camera3D::PostMask{.layers = 2}}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), passes + 3);
    EXPECT_EQ(countDraws(), draws + 6);

    camera.post.effects = {{.name = "scanlines", .mask = Camera3D::PostMask{.layers = 2, .stencil = 1, .invert = true}}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), passes + 3);
    EXPECT_EQ(countDraws(), draws + 5);

    world->setStencil(stenciled, 0);
    fixture.frames(1);
    EXPECT_EQ(countDraws(), draws + 4);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Effects that name the same mask share it, effects of other masks draw their own, and every masked effect mixes its result, next to the G-buffer pass that the masks read.
TEST_F(PostMasks3DTest, SharesOneMaskBetweenTheEffectsThatNameIt) {
    camera.post.effects = {{"scanlines"}, {"palette"}};
    fixture.frames(1);
    const std::size_t passes = countPasses();

    const Camera3D::PostMask mask{.layers = 2};
    camera.post.effects = {{.name = "scanlines", .mask = mask}, {.name = "palette", .mask = mask}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), passes + 4);

    camera.post.effects = {{.name = "scanlines", .mask = mask}, {.name = "palette", .mask = Camera3D::PostMask{.layers = 1}}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), passes + 5);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A frame that draws the masks of the frame before allocates no more than a frame of the same effects without masks.
TEST_F(PostMasks3DTest, AllocatesNothingForTheMasksOfTheFrameBefore) {
    // clang-format off
    const auto measure = [this] {
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    camera.post.effects = {{"scanlines"}, {"palette"}};
    const std::size_t plain = measure();

    camera.post.effects = {{.name = "scanlines", .mask = Camera3D::PostMask{.layers = 2}}, {.name = "palette", .mask = Camera3D::PostMask{.layers = 1, .invert = true}}};
    const std::size_t masked = measure();
    EXPECT_EQ(masked, plain);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A device that samples no depth image cannot tell the surfaces of a mask in sight, so the masked effect does not run and the log says why once.
TEST(PostMasks3DDeviceTest, SkipsAMaskedEffectWhereTheDeviceSamplesNoDepth) {
    // clang-format off
    const auto makeDevice = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        for (const gpu::Device::PixelFormat format : {gpu::Device::PixelFormat::Depth16, gpu::Device::PixelFormat::Depth32Float, gpu::Device::PixelFormat::Depth24Stencil8, gpu::Device::PixelFormat::Depth32FloatStencil8}) {
            capabilities.getFormat(format).sample = false;
        }

        return std::make_unique<gpu::NullDevice>(gpu::Device::Language::None, capabilities);
    };
    // clang-format on
    test::EngineFixture fixture({}, nullptr, test::EngineFixture::Options{.gpuDevice = makeDevice});
    ASSERT_TRUE(fixture.readShaders3D());
    std::vector<std::string> warnings;
    // clang-format off
    test::LogListener listener([&warnings](core::Log::Level level, std::string_view line) {
        if (level == core::Log::Level::Warning) {
            warnings.emplace_back(line);
        }
    });
    // clang-format on

    const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}}));
    fixture.package().setFile("content/shaders/post-scanlines.shader", test::MaterialShaders::postScanlines());
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/post-scanlines.shader");
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getRenderer();
    const core::Connection connection = renderer.addPostEffect("scanlines", std::make_shared<PostMaterial3D>(fixture.engine().getGraphics(), PostMaterial3D::Options{.shader = shader}));
    Camera3D camera;
    camera.position = {0.0F, 1.0F, 6.0F};
    camera.post.effects = {{.name = "scanlines", .mask = Camera3D::PostMask{}}};
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&world, &camera](core::Engine& engine) {
        engine.getService<graphics3d::Graphics3DPlugin>().getRenderer().render(world, camera);
    }));
    // clang-format on
    fixture.frames(2);
    listener.stop();

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    ASSERT_EQ(warnings.size(), 1U);
    EXPECT_TRUE(warnings[0].ends_with("The effect of the lens of 3D views \"scanlines\" does not run on this device. The camera gives it a mask, which tells the surfaces in sight by the depth of the view, and this device samples no depth image of the format of 3D views.")) << warnings[0];
}

} // namespace haylen::graphics3d
