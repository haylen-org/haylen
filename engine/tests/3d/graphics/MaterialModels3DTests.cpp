#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/MapTexture3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"

namespace haylen::graphics3d {

// The models of a material, the options that each one takes and the environment mapping, and the variants that draw them.
class MaterialModels3DTest : public ::testing::Test {
  protected:
    using Model = Material3D::Model;
    using Options = Material3D::Options;

    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        const graphics::Image image(2, 2);
        const std::array<const graphics::Image*, 1> images{&image};
        layers = MapTexture3D::create(fixture.engine().getGraphics(), images);
        colors = fixture.engine().getGraphics().createTexture(image);
        values = fixture.engine().getGraphics().createTexture(image, {.colorSpace = graphics::Texture::ColorSpace::Linear});
        camera.position = {0.0F, 1.0F, 6.0F};
    }

    // The options that make a valid material of the model.
    [[nodiscard]] Options makeOptions(Model model) const {
        Options options{.model = model};
        if (model == Model::ShadowOnly) {
            options.alphaMode = Material3D::AlphaMode::Blend;
        }

        if (model == Model::Matcap) {
            options.matcapTexture = colors;
        }

        return options;
    }

    // The sentence that refuses the options, or nothing for options that make a material.
    [[nodiscard]] static std::string refuse(const Options& options) {
        try {
            static_cast<void>(Material3D::create(options));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    void renderEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    [[nodiscard]] int countDraws() {
        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : fixture.device().getGpu().getLastFrame().passes) {
            draws += pass.draws;
        }

        return draws;
    }

    test::EngineFixture fixture;
    graphics::Texture layers;
    graphics::Texture colors;
    graphics::Texture values;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

TEST_F(MaterialModels3DTest, RefusesTheOptionsThatAModelLeavesOut) {
    const lighting3d::Environment3D studio = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Studio});
    using Mapping = Material3D::EnvironmentMapping;
    EXPECT_EQ(refuse({.model = Model::Toon, .transmission = 0.5F}), "");
    EXPECT_EQ(refuse({.model = Model::Lambert, .transmission = 0.5F}), "A material of the model \"lambert\" lets no light through, so its transmission must be 0. Give it the model \"lit\", \"toon\" or \"hair\", or set its transmission to 0.");
    EXPECT_NE(refuse({.model = Model::BlinnPhong, .reflectionEnvironment = studio}).find("reflects no sky"), std::string::npos);
    EXPECT_EQ(refuse({.model = Model::BlinnPhong, .environmentMapping = Mapping::Reflection, .reflectionEnvironment = studio}), "");
    EXPECT_NE(refuse({.environmentMapping = Mapping::Refraction}).find("takes an environment mapping"), std::string::npos);
    EXPECT_NE(refuse({.model = Model::ShadowOnly}).find("takes the alpha mode \"blend\""), std::string::npos);
    EXPECT_NE(refuse({.model = Model::Matcap}).find("needs its matcap texture"), std::string::npos);

    const graphics::Shader glow = graphics::Shader::parse(test::MaterialShaders::read("surface-glow"));
    EXPECT_NE(refuse({.model = Model::Toon, .shader = glow}).find("shades in its shader"), std::string::npos);

    EXPECT_NE(refuse({.toonBands = 0.5F}).find("toon bands"), std::string::npos);
    EXPECT_NE(refuse({.toonSoftness = 1.5F}).find("toon softness"), std::string::npos);
    EXPECT_NE(refuse({.hairShift = -2.0F}).find("hair shift"), std::string::npos);
    EXPECT_NE(refuse({.rangeStart = 3.0F, .rangeEnd = 3.0F}).find("two different finite numbers"), std::string::npos);
    EXPECT_NE(refuse({.rangeEnd = std::numeric_limits<float>::infinity()}).find("two different finite numbers"), std::string::npos);
    EXPECT_NE(refuse({.environmentStrength = 2.0F}).find("environment strength"), std::string::npos);
}

// Each model draws in a view, plain and with every texture and map that it reads, under the shadows of a sun, cut by a mask and blended over the light of a view that clears only its depth.
TEST_F(MaterialModels3DTest, DrawsEveryModelThroughAVariantOfTheStandardSurface) {
    const Mesh3D box = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::box({}));
    static_cast<void>(world->addLight({.direction = math::Vec3{0.3F, -1.0F, -0.2F}.getNormalized(), .castsShadows = true}));
    renderEachFrame();
    for (const auto& [name, model] : core::EnumNames<Model>::kNames) {
        SCOPED_TRACE(name);
        const Options plain = makeOptions(model);
        Options textured = plain;
        textured.baseColorTexture = colors;
        textured.normalTexture = values;
        Options mapped = textured;
        mapped.mapTexture = layers;
        mapped.alphaMap.layer = 0;
        mapped.toonRampMap.layer = 0;
        Options displaced = mapped;
        displaced.displacementMap.layer = 0;
        Options blended = mapped;
        blended.alphaMode = Material3D::AlphaMode::Blend;
        Options masked = textured;
        masked.alphaMode = model == Model::ShadowOnly ? Material3D::AlphaMode::Blend : Material3D::AlphaMode::Mask;

        for (const Camera3D::Clear clear : {Camera3D::Clear::Color, Camera3D::Clear::Depth}) {
            camera.clear = clear;
            for (const Options& options : {plain, textured, mapped, displaced, blended, masked}) {
                const MeshInstance3D placed = world->add({.mesh = box, .materials = {Material3D::create(options)}});
                fixture.frames(2);
                ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
                EXPECT_GE(countDraws(), 1);
                world->remove(placed);
            }
        }
    }
}

// The cheap models and the models without lights read the maps of a material on the texture coordinates and normals of a mesh alone, and hair its strands along those coordinates.
TEST_F(MaterialModels3DTest, NamesWhatAMeshLacksForItsModel) {
    struct Case {
        std::vector<math::Vec2> uv0{};
        Options material;
        std::string_view sentence;
    };
    const std::array<Case, 2> cases{{
        {
            .material = {.model = Model::Hair},
            .sentence = "The strands of a material of the model \"hair\" run along the texture coordinates of the mesh it draws, which the mesh lacks. Give the mesh texture coordinates.",
        },
        {
            .uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {0.5F, 0.0F}},
            .material = {.model = Model::Lambert, .mapTexture = layers, .alphaMap = {.layer = 0}},
            .sentence = "A material of the model \"lambert\" reads its maps, its projection, its stochastic tiling and its normals in the space of the mesh on a mesh with normals, which the mesh it draws lacks. Give the mesh normals, or the material the model \"lit\" or \"unlit\".",
        },
    }};

    renderEachFrame();
    for (const Case& each : cases) {
        const MeshData3D triangle{.positions = {{-1.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}}, .uv0 = each.uv0, .indices = {0, 1, 2}};
        world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = Mesh3D::create(fixture.engine().getGraphics(), triangle), .materials = {Material3D::create(each.material)}}));
        fixture.frames(1);
        ASSERT_NE(fixture.engine().getError(), nullptr);
        EXPECT_EQ(std::string_view(fixture.engine().getError()->what()), each.sentence);
        ASSERT_TRUE(fixture.engine().clearError());
    }
}

} // namespace haylen::graphics3d
