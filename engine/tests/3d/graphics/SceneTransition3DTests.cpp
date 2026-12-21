#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <set>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/SceneTransition3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The scene transitions of 3D on the headless engine: the names under which the 3D graphics plugin offers them, the images with depth that their changes make, and the pass of the frame that draws them.
class SceneTransition3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 6.0F};
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}}));
        fixture.engine().getService<core::SceneManager>().replace(makeScene());
        fixture.frames(1);
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Graphics3DPlugin>().getRenderer();
    }

    // A scene that draws the world through the camera.
    [[nodiscard]] std::shared_ptr<core::Scene> makeScene() {
        // clang-format off
        return std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<graphics3d::Graphics3DPlugin>().getRenderer().render(world, camera);
        });
        // clang-format on
    }

    // Replaces the scene with another one through the effect of the name over a second.
    void change(const std::string& effect) {
        core::SceneManager& scenes = fixture.engine().getService<core::SceneManager>();
        scenes.replace(makeScene(), {.transition = {.duration = 1.0F, .effect = scenes.makeEffect(effect, {})}});
    }

    // The image of the incoming scenes of the change that runs.
    [[nodiscard]] graphics::RenderTarget getIncomingImage() {
        for (const core::SceneView& view : fixture.engine().getService<core::SceneManager>().getViews()) {
            if (view.current && view.target.isValid()) {
                return view.target;
            }
        }

        return {};
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// The 3D graphics plugin offers every kind to the scene manager under its own name, each one showing both scenes throughout with images whose depth takes the format of 3D views.
TEST_F(SceneTransition3DTest, OffersEveryKindToTheSceneManagerByItsName) {
    std::set<SceneTransition3D::Kind> kinds;
    for (const auto& [name, kind] : core::EnumNames<SceneTransition3D::Kind>::kNames) {
        kinds.insert(kind);
        const std::shared_ptr<core::TransitionEffect> effect = fixture.engine().getService<core::SceneManager>().makeEffect(name, {});
        ASSERT_NE(effect, nullptr) << name;
        const auto* transition = dynamic_cast<const SceneTransition3D*>(effect.get());
        ASSERT_NE(transition, nullptr) << name;
        EXPECT_EQ(transition->getKind(), kind) << name;
        EXPECT_EQ(effect->getSwitchProgress(), 0.0F) << name;
        EXPECT_EQ(effect->getExitProgress(), 1.0F) << name;
        EXPECT_EQ(effect->getDepthFormat(), std::optional(getRenderer().getDepthFormat())) << name;
    }

    EXPECT_EQ(kinds.size(), core::EnumNames<SceneTransition3D::Kind>::kNames.size());
}

// A change through a transition of 3D makes images that keep the depth of their 3D views in a texture, while a transition of 2D makes images of colors alone.
TEST_F(SceneTransition3DTest, MakesTheImagesOfAChangeWithTheDepthThatItsEffectReads) {
    change("depthWipe");
    fixture.frames(2, 0.1);
    const graphics::RenderTarget deep = getIncomingImage();
    ASSERT_TRUE(deep.isValid());
    EXPECT_EQ(deep.getOptions().depthFormat, std::optional(getRenderer().getDepthFormat()));
    EXPECT_TRUE(deep.getDepthTexture().isValid());
    fixture.frames(12, 0.1);

    change("crossFade");
    fixture.frames(2, 0.1);
    const graphics::RenderTarget flat = getIncomingImage();
    ASSERT_TRUE(flat.isValid());
    EXPECT_FALSE(flat.getOptions().depthFormat.has_value());
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Every kind draws one triangle over the screen, after the views of both scenes wrote their depths into the images, and the screen shows nothing else of the scenes.
TEST_F(SceneTransition3DTest, DrawsEachFrameOfTheTransitionWithOneTriangleOverTheScreen) {
    for (const auto& [name, kind] : core::EnumNames<SceneTransition3D::Kind>::kNames) {
        change(std::string(name));
        fixture.frames(3, 0.1);
        const gpu::NullDevice::FrameRecord& frame = fixture.device().getGpu().getLastFrame();
        const auto screen = std::ranges::find_if(frame.passes, [](const gpu::NullDevice::PassRecord& pass) { return pass.swapchain; });
        ASSERT_NE(screen, frame.passes.end()) << name;
        EXPECT_EQ(screen->draws, 1) << name;
        fixture.frames(12, 0.1);
    }

    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A device that samples no depth image of the format of 3D views cannot tell how far the surfaces of the scenes lie, so a transition of 3D stops the app with the sentence that names a transition of 2D.
TEST(SceneTransition3DDeviceTest, RefusesToDrawOnADeviceThatSamplesNoDepth) {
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
    core::SceneManager& scenes = fixture.engine().getService<core::SceneManager>();
    const std::shared_ptr<core::TransitionEffect> effect = scenes.makeEffect("depthBlend", {});
    ASSERT_NE(effect, nullptr);
    EXPECT_FALSE(effect->getDepthFormat().has_value());

    scenes.replace(std::make_shared<test::DrawingScene>([](core::Engine&) {}));
    fixture.frames(1);
    scenes.replace(std::make_shared<test::DrawingScene>([](core::Engine&) {}), {.transition = {.duration = 1.0F, .effect = effect}});
    fixture.frames(2, 0.1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string(fixture.engine().getError()->what()).find("this device samples no depth image of the format of 3D views"), std::string::npos) << fixture.engine().getError()->what();
}

} // namespace haylen::graphics3d
