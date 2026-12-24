#include "haylen/3d/graphics/AntialiasingMaterial3D.hpp"

#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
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

// The antialiasing materials of 3D views, shaders of apps on the library `haylen/3d/antialiasing3d.glsl` that smooth the edges of a view.
class AntialiasingMaterial3DTest : public ::testing::Test {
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

    [[nodiscard]] std::shared_ptr<AntialiasingMaterial3D> makeMaterial(const std::string& shader, std::vector<math::Vec2> jitter) {
        return std::make_shared<AntialiasingMaterial3D>(fixture.engine().getGraphics(), AntialiasingMaterial3D::Options{.shader = getShader(shader), .jitter = std::move(jitter)});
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

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A view that holds still draws the pass of the material until its history gathered every frame, then shows the history without it, and gathers again once a value of the material or the file of its shader changes.
TEST_F(AntialiasingMaterial3DTest, KeepsTheHistoryOfAStillViewUntilTheMaterialChanges) {
    const std::shared_ptr<AntialiasingMaterial3D> material = makeMaterial("antialiasing-gather", {{-0.25F, 0.25F}, {0.25F, -0.25F}, {0.0F, 0.0F}});
    const core::Connection connection = getRenderer().addAntialiasing("gather", material);
    camera.antialiasing = "gather";
    renderWorldEachFrame();
    fixture.frames(4);
    const std::size_t gathering = countPasses();
    EXPECT_TRUE(getRenderer().isSettling());

    fixture.frames(static_cast<int>(ViewEffect3D::kNoiseFrames) + 8);
    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_EQ(countPasses(), gathering - 1);

    const std::array<float, 1> feedback{0.9F};
    material->set("feedback", feedback);
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isSettling());
    EXPECT_EQ(countPasses(), gathering);

    fixture.frames(static_cast<int>(ViewEffect3D::kNoiseFrames) + 8);
    EXPECT_FALSE(getRenderer().isSettling());
    EXPECT_EQ(fixture.engine().getAssets().reload("shaders/antialiasing-gather.shader").inPlace, 1U);
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isSettling());
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A shader written for a post material keeps its uniforms where the library of antialiasing materials keeps its own, and the error names the binding to move them to.
TEST_F(AntialiasingMaterial3DTest, RefusesTheShaderOfAPostMaterial) {
    try {
        static_cast<void>(makeMaterial("post-glow", {}));
        FAIL() << "The shader of a post material made an antialiasing material.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The shader \"post-glow\" declares its uniform block \"glow_params\" at binding 2, which the library \"haylen/3d/antialiasing3d.glsl\" keeps for the numbers of the view. Declare the uniform blocks of the material from binding 3.");
    }
}

} // namespace haylen::graphics3d
