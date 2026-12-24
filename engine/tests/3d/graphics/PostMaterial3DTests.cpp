#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/PostMaterial3D.hpp"
#include "haylen/3d/graphics/PostSettings3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/ShaderValues.hpp"
#include "haylen/math/Color.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The post materials of 3D views, shaders of apps on the library `haylen/3d/post3d.glsl` that run at a stage of the post chain of a camera.
class PostMaterial3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 1.0F, 4.0F};
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({})), .materials = {Material3D::create()}}));
    }

    [[nodiscard]] Renderer3D& getRenderer() {
        return fixture.engine().getService<graphics3d::Renderer3D>();
    }

    // The post material of `test::MaterialShaders::postScanlines`.
    [[nodiscard]] graphics::Shader getScanlines() {
        fixture.package().setFile("content/shaders/post-scanlines.shader", test::MaterialShaders::postScanlines());
        return fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/post-scanlines.shader");
    }

    // The post material of `shaders/post-glow.glsl`, whose variant with the feature `bright` keeps the bright light and whose program adds it where a surface faces up.
    [[nodiscard]] graphics::Shader getGlow() {
        fixture.package().setFile("content/shaders/post-glow.shader", test::MaterialShaders::read("post-glow"));
        return fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/post-glow.shader");
    }

    [[nodiscard]] graphics::Shader getTint() {
        fixture.package().setFile("content/shaders/tint.shader", test::MaterialShaders::tint());
        return fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/tint.shader");
    }

    [[nodiscard]] std::shared_ptr<PostMaterial3D> makeMaterial(PostEffect3D::Stage stage) {
        return std::make_shared<PostMaterial3D>(fixture.engine().getGraphics(), PostMaterial3D::Options{.shader = getScanlines(), .stage = stage});
    }

    // Draws the world through the camera every frame and keeps the sentence of a camera that cannot draw.
    void renderWorldEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            try {
                engine.getService<graphics3d::Renderer3D>().render(world, camera);
            } catch (const std::invalid_argument& error) {
                refusal = error.what();
            }
        }));
        // clang-format on
    }

    [[nodiscard]] std::size_t countPasses() {
        return fixture.device().getGpu().getLastFrame().passes.size();
    }

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    std::string refusal;
};

// A post material runs a shader with one program of its own, which binds no multisampled texture and no storage buffer.
TEST_F(PostMaterial3DTest, RefusesAShaderThatItCannotRun) {
    graphics::Device& graphics = fixture.engine().getGraphics();
    EXPECT_THROW(PostMaterial3D(graphics, {}), std::invalid_argument);

    fixture.package().setFile("content/shaders/samples.shader", test::MaterialShaders::read("samples"));
    const graphics::Shader samples = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/samples.shader");
    try {
        PostMaterial3D refused(graphics, {.shader = samples});
        FAIL() << "A shader with a multisampled texture made a post material.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The shader \"samples\" declares the multisampled texture \"view_samples\", which a post material cannot bind. Declare it as a \"texture2D\" to sample a texture of the material.");
    }
}

// The values of a post material belong to its shader by name, zero until set, and values of another shader are refused.
TEST_F(PostMaterial3DTest, KeepsTheValuesOfItsShaderByName) {
    const std::shared_ptr<PostMaterial3D> material = makeMaterial(PostEffect3D::Stage::Display);
    const graphics::Shader& shader = material->getOptions().shader;
    EXPECT_EQ(material->getStage(), PostEffect3D::Stage::Display);
    EXPECT_EQ(material->getValues().get(shader, "strength"), std::vector<float>{0.0F});

    const std::array<float, 1> strength{0.25F};
    material->set("strength", strength);
    material->set("tint", math::Color{1.0F, 0.5F, 0.25F, 1.0F});
    EXPECT_EQ(material->getValues().get(shader, "strength"), std::vector<float>{0.25F});
    EXPECT_EQ(material->getValues().get(shader, "tint"), (std::vector<float>{1.0F, 0.5F, 0.25F, 1.0F}));
    EXPECT_THROW(material->set("missing", strength), std::invalid_argument);

    const graphics::Shader tint = getTint();
    graphics::ShaderValues other;
    const std::array<float, 2> offset{1.0F, 2.0F};
    other.set(tint, "offset", offset);
    EXPECT_THROW(material->setValues(other), std::invalid_argument);
    EXPECT_EQ(material->getValues().get(shader, "strength"), std::vector<float>{0.25F});
}

// A view whose camera runs a post material of the display draws its colors of the display and the pass of the material before it copies them into its area, and one of the output encodes them in a pass of its own first.
TEST_F(PostMaterial3DTest, RunsAtTheStagesOfTheDisplayAndTheOutput) {
    const core::Connection display = getRenderer().addPostEffect("scanlines", makeMaterial(PostEffect3D::Stage::Display));
    const core::Connection output = getRenderer().addPostEffect("palette", makeMaterial(PostEffect3D::Stage::Output));
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t plain = countPasses();

    camera.post.effects = {{"scanlines"}};
    fixture.frames(1);
    EXPECT_EQ(refusal, "");
    EXPECT_EQ(countPasses(), plain + 2);

    camera.post.effects = {{"palette"}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), plain + 3);

    camera.post.effects = {{"palette"}, {"scanlines"}};
    fixture.frames(1);
    EXPECT_EQ(countPasses(), plain + 4);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A camera gives a post material values of its own shader, and values of another shader keep the camera from drawing.
TEST_F(PostMaterial3DTest, TakesTheValuesThatACameraGivesIt) {
    const std::shared_ptr<PostMaterial3D> material = makeMaterial(PostEffect3D::Stage::Display);
    const core::Connection connection = getRenderer().addPostEffect("scanlines", material);
    PostMaterial3D::Settings settings{.shader = material->getOptions().shader};
    const std::array<float, 1> strength{0.5F};
    settings.values.set(settings.shader, "strength", strength);
    camera.post.effects = {{.name = "scanlines", .settings = PostSettings3D::of(settings)}};
    renderWorldEachFrame();
    fixture.frames(1);
    EXPECT_EQ(refusal, "");

    camera.post.effects = {{.name = "scanlines", .settings = PostSettings3D::of(PostMaterial3D::Settings{.shader = getTint()})}};
    fixture.frames(1);
    EXPECT_EQ(refusal, "The camera gives the effect \"scanlines\" settings that it refuses. The values that the camera gives the post material of the shader \"post-scanlines\" are for another shader.");
}

// A post material of the scene changes the light of a still view when its values or the pixels of its textures change, which lets the antialiasing gather its frames again.
TEST_F(PostMaterial3DTest, SettlesTheViewWhenTheMaterialOfTheSceneChanges) {
    const std::shared_ptr<PostMaterial3D> material = makeMaterial(PostEffect3D::Stage::Scene);
    const core::Connection connection = getRenderer().addPostEffect("scanlines", material);
    camera.post.effects = {{"scanlines"}};
    renderWorldEachFrame();
    fixture.frames(3);
    EXPECT_FALSE(getRenderer().isSettling());

    const std::array<float, 1> strength{0.5F};
    material->set("strength", strength);
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isSettling());

    graphics::Device& graphics = fixture.engine().getGraphics();
    const graphics::Texture pattern = graphics.createDynamicTexture(1, 1, math::Color::white());
    material->setTexture("pattern", pattern);
    fixture.frames(3);
    EXPECT_FALSE(getRenderer().isSettling());

    const std::array<std::uint8_t, 4> pixels{255, 0, 0, 255};
    graphics.updateTexture(pattern, pixels);
    fixture.frames(1);
    EXPECT_TRUE(getRenderer().isSettling());
}

// A post material asks the view for the images of its G-buffer that the programs of its passes declare, and its passes before the last one draw into images of their own, each a pass of the frame.
TEST_F(PostMaterial3DTest, ReadsTheGBufferOfTheViewInPassesOnSmallerImages) {
    graphics::Device& graphics = fixture.engine().getGraphics();
    const gpu::Device::Capabilities& capabilities = graphics.getGpu().getCapabilities();
    const auto single = std::make_shared<PostMaterial3D>(graphics, PostMaterial3D::Options{.shader = getGlow(), .stage = PostEffect3D::Stage::Lens});
    const auto passes = std::make_shared<PostMaterial3D>(graphics, PostMaterial3D::Options{.shader = getGlow(), .stage = PostEffect3D::Stage::Lens, .passes = {{.features = {"bright"}, .scale = 4}, {}}});
    const PostEffect3D::Needs needs = passes->getNeeds(Tier3D::Modern, capabilities);
    EXPECT_TRUE(needs.depth);
    EXPECT_TRUE(needs.normals);
    EXPECT_FALSE(needs.motion);
    EXPECT_FALSE(makeMaterial(PostEffect3D::Stage::Lens)->getNeeds(Tier3D::Modern, capabilities).depth);

    const core::Connection one = getRenderer().addPostEffect("glow", single);
    const core::Connection two = getRenderer().addPostEffect("glowPasses", passes);
    const std::array<float, 2> values{0.5F, 2.0F};
    passes->set("threshold", std::span(values).first(1));
    passes->set("strength", std::span(values).last(1));
    camera.post.effects = {{"glow"}};
    renderWorldEachFrame();
    fixture.frames(1);
    const std::size_t singlePasses = countPasses();

    camera.post.effects = {{"glowPasses"}};
    fixture.frames(1);
    EXPECT_EQ(refusal, "");
    EXPECT_EQ(countPasses(), singlePasses + 1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// Two materials of one shader each draw the variants of their own passes, whichever of them drew first.
TEST_F(PostMaterial3DTest, DrawsTheVariantOfEachMaterialOfAShader) {
    graphics::Device& graphics = fixture.engine().getGraphics();
    const auto plain = std::make_shared<PostMaterial3D>(graphics, PostMaterial3D::Options{.shader = getGlow(), .stage = PostEffect3D::Stage::Lens});
    const auto bright = std::make_shared<PostMaterial3D>(graphics, PostMaterial3D::Options{.shader = getGlow(), .stage = PostEffect3D::Stage::Lens, .passes = {{.features = {"bright"}}}});
    const core::Connection one = getRenderer().addPostEffect("plain", plain);
    const core::Connection two = getRenderer().addPostEffect("bright", bright);
    camera.post.effects = {{"plain"}};
    renderWorldEachFrame();
    fixture.frames(2);
    const std::uint64_t compiled = graphics.getGpu().getPipelineCounts().compiled;

    camera.post.effects = {{"plain"}, {"bright"}};
    fixture.frames(1);
    EXPECT_EQ(refusal, "");
    EXPECT_EQ(graphics.getGpu().getPipelineCounts().compiled, compiled + 1);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A pass names a variant that the shader holds, divides the size of the view by a whole number from 1 to 16 and draws the image of the view at its own size when it is the last.
TEST_F(PostMaterial3DTest, RefusesPassesThatItCannotDraw) {
    graphics::Device& graphics = fixture.engine().getGraphics();
    // clang-format off
    const auto refuse = [&](std::vector<PostMaterial3D::Pass> passes) {
        try {
            PostMaterial3D refused(graphics, {.shader = getGlow(), .passes = std::move(passes)});
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }

        return std::string();
    };
    // clang-format on

    EXPECT_EQ(refuse({{.features = {"blur"}, .scale = 2}, {}}), "The shader \"post-glow\" holds no variant of its program \"glow\" with the features \"blur\", which pass 1 of a post material draws. Declare the features with \"@feature\" and the variant with \"@variants\" in its source.");
    EXPECT_EQ(refuse({{.features = {"bright"}, .scale = 17}, {}}), "The scale of a pass of a post material divides the size of the view and must be a whole number from 1 to 16.");
    EXPECT_EQ(refuse({{.features = {"bright"}, .scale = 2}}), "The last pass of a post material draws the image of the view, so its scale must be 1.");
    EXPECT_EQ(refuse({{.features = {"bright"}, .scale = 2}, {}}), "");
}

} // namespace haylen::graphics3d
