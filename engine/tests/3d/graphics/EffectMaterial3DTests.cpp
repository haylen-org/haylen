#include "haylen/3d/graphics/EffectMaterial3D.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Denoiser3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The effect materials of 3D views, shaders of apps on the library `haylen/3d/effect3d.glsl` that measure the light of the screen.
class EffectMaterial3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 4.0F};
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}}));
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<Renderer3D>();
    }

    [[nodiscard]] graphics::Shader getShader(const std::string& name) {
        fixture.package().setFile("content/shaders/" + name + ".shader", test::MaterialShaders::read(name));
        return fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/" + name + ".shader");
    }

    // The occlusion of the shader of the tests at half the size of the view, with or without a denoiser.
    [[nodiscard]] std::shared_ptr<EffectMaterial3D> makeMaterial(std::optional<Denoiser3D::Options> denoise) {
        const auto material = std::make_shared<EffectMaterial3D>(fixture.engine().getGraphics(), EffectMaterial3D::Options{.shader = getShader("effect-corners"), .passes = {{.features = {}, .scale = 2}}, .denoise = denoise});
        material->set("radius", kOne);
        material->set("strength", kOne);
        return material;
    }

    // Draws the world through the camera every frame.
    void renderWorldEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] std::size_t countPasses() {
        return fixture.device().getGpu().getLastFrame().passes.size();
    }

    static constexpr std::array<float, 1> kOne{1.0F};

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A view that holds still measures until its denoiser gathered every pattern of the noise, then shows what it gathered without measuring, and measures again once a value of the material changes.
TEST_F(EffectMaterial3DTest, MeasuresAStillViewUntilItGatheredTheNoiseAndAgainOnceAValueChanges) {
    const std::shared_ptr<EffectMaterial3D> material = makeMaterial(Denoiser3D::Options{});
    const core::Connection connection = getRenderer().addEffect("corners", material);
    camera.effects = {"corners"};
    renderWorldEachFrame();
    fixture.frames(4);
    const std::size_t gathering = countPasses();
    EXPECT_TRUE(getRenderer().isSettling());

    // The pass of the shader, the history and the two passes of the blur rest, and the pass that brings the result to the size of the view goes on.
    fixture.frames(static_cast<int>(ViewEffect3D::kNoiseFrames) + 8);
    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_EQ(countPasses(), gathering - 4);

    const std::array<float, 1> radius{0.5F};
    material->set("radius", radius);
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isSettling());
    EXPECT_EQ(countPasses(), gathering);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Only a denoiser brings a smaller image to the size of the view, so a last pass with a scale is refused without one.
TEST_F(EffectMaterial3DTest, RefusesAScaledLastPassWithoutADenoiser) {
    try {
        static_cast<void>(makeMaterial(std::nullopt));
        FAIL() << "A scaled last pass drew without a denoiser.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The last pass of an effect material draws the image of the view, so its scale must be 1.");
    }
}

} // namespace haylen::graphics3d
