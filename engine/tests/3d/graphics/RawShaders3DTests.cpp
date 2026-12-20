#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The raw shaders of apps, which write their own vertex and fragment stages on the library `haylen/raw3d.glsl` and draw their color as it is in every pass of a view.
class RawShaders3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 2.0F, 6.0F};
    }

    [[nodiscard]] gpu::NullDevice& getGpu() {
        return fixture.device().getGpu();
    }

    // The raw shader of a source, which the app compiles as it compiles its other shaders.
    [[nodiscard]] graphics::Shader compile(const std::string& name, const char* source) {
        fixture.package().setFile("content/shaders/" + name + ".shader", test::MaterialShaders::compile(name, source));
        return fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/" + name + ".shader");
    }

    // The raw shader of `test::MaterialShaders::rawPattern`.
    [[nodiscard]] graphics::Shader getPattern() {
        fixture.package().setFile("content/shaders/pattern.shader", test::MaterialShaders::rawPattern());
        return fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/pattern.shader");
    }

    // A quad of 1 meter that stands on the ground and faces the camera, with or without its normals and texture coordinates.
    [[nodiscard]] Mesh3D makeQuad(bool attributes) {
        MeshData3D data;
        data.positions = {{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0F}, {-0.5F, 1.0F, 0.0F}};
        if (attributes) {
            data.normals.assign(4, {0.0F, 0.0F, 1.0F});
            data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        }

        data.indices = {0, 1, 2, 0, 2, 3};
        return Mesh3D::create(fixture.engine().getGraphics(), data);
    }

    void renderWorldEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<plugins::Graphics3DPlugin>().getRenderer().render(world, camera);
        }));
        // clang-format on
    }

    // The draws of every pass of the last frame.
    [[nodiscard]] int countDraws() {
        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            draws += pass.draws;
        }

        return draws;
    }

    // A raw shader that reads only the positions of its mesh and draws white with the normal of each face, on the variants of the views alone.
    // clang-format off
    static constexpr const char* kFlatSource = R"(@include haylen/raw3d.glsl

@vs flat_vs
@include_block haylen_raw3d_vertex

in vec3 position;

out vec3 flat_world_position;

void main() {
    flat_world_position = (haylen_raw_model() * vec4(position, 1.0)).xyz;
    gl_Position = haylen_raw_clip(flat_world_position, flat_world_position);
}
@end

@fs flat_fs
@include_block haylen_raw3d_fragment

in vec3 flat_world_position;

void main() {
    haylen_raw_write(vec4(1.0), flat_world_position, flat_world_position);
}
@end

@program raw3d flat_vs flat_fs

@variants raw3d [mask]
)";
    // clang-format on

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// A raw shader draws in every pass of a view, as a surface does: the view and its G-buffer for the ambient occlusion, the mask of the outline of its instance, the revealage of weighted transparency for a blended material, and the shadow maps of a sun and of a spot light whose variance filter reads the moments of its casters, with the transmittance map for the blended one.
TEST_F(RawShaders3DTest, DrawsInEveryPassOfAView) {
    const graphics::Shader pattern = getPattern();
    const Mesh3D quad = makeQuad(true);
    const Material3D opaque = Material3D::create({.model = Material3D::Model::Unlit, .shader = pattern});
    const Material3D masked = Material3D::create({.model = Material3D::Model::Unlit, .alphaMode = Material3D::AlphaMode::Mask, .shader = pattern});
    const Material3D blended = Material3D::create({.model = Material3D::Model::Unlit, .alphaMode = Material3D::AlphaMode::Blend, .shader = pattern});
    const MeshInstance3D outlined = world->add({.mesh = quad, .materials = {opaque}});
    world->setOutline(outlined, RenderWorld3D::Outline{});
    static_cast<void>(world->add({.mesh = quad, .materials = {masked}, .transform = math::Mat4::compose({1.5F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->add({.mesh = quad, .materials = {blended}, .transform = math::Mat4::compose({-1.5F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})}));
    static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true}));
    static_cast<void>(world->addLight({.type = RenderWorld3D::LightType::Spot, .position = {0.0F, 3.0F, 1.0F}, .range = 10.0F, .castsShadows = true, .shadowFilter = RenderWorld3D::ShadowFilter::Vsm}));
    camera.effects = {"ambientOcclusion"};
    camera.transparency = Camera3D::Transparency::Weighted;
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    const Renderer3D::Stats& stats = fixture.engine().getService<plugins::Graphics3DPlugin>().getRenderer().getStats();
    EXPECT_EQ(stats.shadowTiles, 5U) << "The four cascades of the sun and the spot light each draw their casters.";
    EXPECT_GE(countDraws(), 12) << "Each of the three quads draws in its view and its two shadow maps, and the opaque and masked ones in the G-buffer, the blended one in the revealage and the outlined one in the mask of outlines.";
}

// A blended raw shader in a view whose camera clears only its depth draws in the pass of the blended surfaces, which also covers the light that the surfaces behind it add to what lies behind the view.
TEST_F(RawShaders3DTest, DrawsABlendedObjectInAViewThatClearsOnlyItsDepth) {
    const graphics::Shader pattern = getPattern();
    const Material3D blended = Material3D::create({.model = Material3D::Model::Unlit, .alphaMode = Material3D::AlphaMode::Blend, .shader = pattern});
    static_cast<void>(world->add({.mesh = makeQuad(true), .materials = {blended}}));
    camera.clear = Camera3D::Clear::Depth;
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();

    int addingDraws = 0;
    for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
        if (pass.colors == 2) {
            addingDraws += pass.draws;
        }
    }

    EXPECT_EQ(addingDraws, 1);
}

// A raw shader draws its color as it is and reads no depth of its view, so a material that asks for the lights of its world or a soft edge names the key to change.
TEST_F(RawShaders3DTest, RefusesALitMaterialAndASoftDistance) {
    const graphics::Shader pattern = getPattern();
    try {
        static_cast<void>(Material3D::create({.shader = pattern}));
        FAIL() << "The lit material was not refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The raw shader \"pattern\" draws its color as it is, without the lights of its world. Set the \"model\" of its material to \"unlit\".");
    }

    try {
        static_cast<void>(Material3D::create({.model = Material3D::Model::Unlit, .alphaMode = Material3D::AlphaMode::Blend, .softDistance = 0.5F, .shader = pattern}));
        FAIL() << "The soft material was not refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The raw shader \"pattern\" reads no depth of its view, so it does not fade softly. Set the \"softDistance\" of its material to 0.");
    }
}

// A raw shader reads the attributes of its mesh by their names, so a mesh without one of them fails at its first draw with the name of the attribute.
TEST_F(RawShaders3DTest, RefusesAMeshWithoutAnAttributeThatTheShaderReads) {
    const Material3D material = Material3D::create({.model = Material3D::Model::Unlit, .shader = getPattern()});
    static_cast<void>(world->add({.mesh = makeQuad(false), .materials = {material}}));
    renderWorldEachFrame();
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The shader \"pattern\" reads the attribute \"normal\", which the mesh lacks. Read only the attributes that the mesh has, or give the mesh that attribute.");
}

// A raw shader that declares its own variants draws only in the passes they hold, and a pass that it lacks names the lines of its own program to change.
TEST_F(RawShaders3DTest, NamesTheVariantsOfTheRawProgramThatADrawLacks) {
    const Material3D material = Material3D::create({.model = Material3D::Model::Unlit, .shader = compile("flat", kFlatSource)});
    static_cast<void>(world->add({.mesh = makeQuad(false), .materials = {material}}));
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_GE(countDraws(), 1);

    camera.effects = {"ambientOcclusion"};
    fixture.frames(1);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The shader \"flat\" has no variant with the features \"gbuffer\", \"motion\", which a draw of its material needs. Add them to its \"@variants raw3d\" lines, or leave those lines out to take the variants of \"haylen/raw3d.glsl\".");
}

} // namespace haylen::graphics3d
