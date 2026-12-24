#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Plane3D.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// Loads `.material3d` files as the asset `material3d`, whose textures, images and shader load from the package first, and changes the material in place when hot reload reads its file again.
class MaterialFile3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.package().setFile("content/textures/crate.png", test::TestFiles::pngImage(4, 4, 0xC08040FFU));
        fixture.package().setFile("content/textures/crate-normal.png", test::TestFiles::pngImage(4, 4, 0x8080FFFFU));
        fixture.package().setFile("content/shaders/glow.shader", test::MaterialShaders::read("surface-glow"));
    }

    void write(const std::string& path, const std::string& text) {
        fixture.package().setFile("content/" + path, test::TestFiles::bytes(text));
    }

    [[nodiscard]] Material3D load(const std::string& path) {
        return fixture.engine().getAssets().load<Material3D>("material3d", path);
    }

    // The sentence of the failure of a load, or nothing for a load that works.
    [[nodiscard]] std::string failLoad(const std::string& path) {
        try {
            static_cast<void>(load(path));
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    test::EngineFixture fixture;
};

// The options take their Lua names, the textures of values load in the color space "linear" and the values of the shader take its uniforms by name.
TEST_F(MaterialFile3DTest, LoadsTheOptionsTexturesShaderAndValuesOfAFile) {
    // clang-format off
    write("materials/crate.material3d", R"({
        "baseColor": "#FF8000",
        "roughness": 0.25,
        "baseColorTexture": "textures/crate.png",
        "normalTexture": {"path": "textures/crate-normal.png", "filter": "nearest"},
        "baseColorTransform": {"scale": [2, 2]},
        "alphaMode": "blend",
        "blend": "additive",
        "renderOrder": 3,
        "stencil": {"compare": "equal", "pass": "incrementClamp", "reference": 4, "writeMask": 15, "backFaces": {"compare": "never"}},
        "contourUnit": "points",
        "contourColor": "#2040FF",
        "tags": ["glowing"],
        "clipPlanes": [{"normal": [0, 2, 0], "distance": 3}, {"normal": [1, 0, 0]}],
        "clipMode": "intersection",
        "clipShadows": true,
        "shader": "shaders/glow.shader",
        "values": {"glow_color": [0.5, 0.25, 1, 1]}
    })");
    // clang-format on

    const Material3D material = load("materials/crate.material3d");
    const Material3D::Options& options = material.getOptions();
    EXPECT_EQ(options.baseColor, math::Color::parse("#FF8000"));
    EXPECT_FLOAT_EQ(options.roughness, 0.25F);
    ASSERT_TRUE(options.baseColorTexture.isValid());
    ASSERT_TRUE(options.normalTexture.isValid());
    EXPECT_EQ(options.normalTexture.getColorSpace(), graphics::Texture::ColorSpace::Linear);
    EXPECT_EQ(options.baseColorTransform.scale, (math::Vec2{2.0F, 2.0F}));
    EXPECT_EQ(options.alphaMode, Material3D::AlphaMode::Blend);
    EXPECT_EQ(options.blend, Material3D::Blend::Additive);
    EXPECT_EQ(options.renderOrder, 3);
    EXPECT_EQ(options.stencil, (Material3D::Stencil{.front = {.compare = gpu::Device::CompareFunction::Equal, .pass = gpu::Device::StencilOperation::IncrementClamp}, .back = gpu::Device::StencilFace{.compare = gpu::Device::CompareFunction::Never}, .reference = 4, .writeMask = 15}));
    EXPECT_EQ(options.contourUnit, Material3D::ContourUnit::Points);
    EXPECT_EQ(options.contourColor, math::Color::parse("#2040FF"));
    EXPECT_EQ(options.tags, std::vector<std::string>{"glowing"});
    EXPECT_EQ(options.clipPlanes, (std::vector<math::Plane3D>{{.normal = {0.0F, 1.0F, 0.0F}, .distance = 1.5F}, {.normal = {1.0F, 0.0F, 0.0F}}}));
    EXPECT_EQ(options.clipMode, ClipPlanes3D::Mode::Intersection);
    EXPECT_TRUE(options.clipShadows);
    ASSERT_TRUE(options.shader.isValid());
    EXPECT_EQ(material.get("glow_color"), (std::vector<float>{0.5F, 0.25F, 1.0F, 1.0F}));
    EXPECT_TRUE(load("materials/crate.material3d") == material);
}

// The options and the values of the file change those of its preset.
TEST_F(MaterialFile3DTest, StartsFromThePresetThatTheFileNames) {
    ASSERT_TRUE(fixture.readShaders3D());
    write("materials/wall.material3d", R"({"preset": "brick", "doubleSided": true, "values": {"pattern_gap": 0.02}, "textures": {"surface_texture": "textures/crate.png"}})");
    const Material3D material = load("materials/wall.material3d");
    EXPECT_TRUE(material.getOptions().doubleSided);
    EXPECT_EQ(material.get("pattern_gap"), std::vector<float>{0.02F});
    EXPECT_GT(material.get("pattern_kind")[0], 0.0F);
    EXPECT_TRUE(material.getTexture("surface_texture").isValid());

    write("materials/both.material3d", R"({"preset": "brick", "shader": "shaders/glow.shader"})");
    EXPECT_NE(failLoad("materials/both.material3d").find(R"(comes with a "preset")"), std::string::npos);

    write("materials/unread.material3d", R"({"preset": "brick", "baseColorTexture": "textures/crate.png"})");
    EXPECT_NE(failLoad("materials/unread.material3d").find(R"(The material file "materials/unread.material3d" makes no material. The preset "brick" takes its texture from "surface_texture" in "textures", not from "baseColorTexture".)"), std::string::npos) << failLoad("materials/unread.material3d");
}

// The key `clipCap` closes the cuts with the material of the file itself, so a surface that is not solid refuses it, or keeps them open, while a file without it leaves them to the clip groups.
TEST_F(MaterialFile3DTest, ClosesItsCutsWithItself) {
    write("materials/section.material3d", R"({"clipCap": true})");
    const Material3D material = load("materials/section.material3d");
    ASSERT_NE(material.findClipCap(), nullptr);
    EXPECT_TRUE(*material.findClipCap() == material);

    EXPECT_FALSE(material.staysOpen());

    write("materials/fence.material3d", R"({"clipCap": false})");
    EXPECT_TRUE(load("materials/fence.material3d").staysOpen());
    write("materials/plain.material3d", "{}");
    EXPECT_FALSE(load("materials/plain.material3d").getOptions().clipCap);

    write("materials/pane.material3d", R"({"alphaMode": "blend", "clipCap": true})");
    EXPECT_NE(failLoad("materials/pane.material3d").find("A cap closes a cut with a solid face"), std::string::npos) << failLoad("materials/pane.material3d");
}

TEST_F(MaterialFile3DTest, NamesTheFileAndTheKeyOfAMistake) {
    write("materials/unknown.material3d", R"({"roughnes": 0.5})");
    EXPECT_NE(failLoad("materials/unknown.material3d").find(R"(has the unknown key "roughnes")"), std::string::npos);

    write("materials/blend.material3d", R"({"blend": "glow"})");
    const std::string blend = failLoad("materials/blend.material3d");
    EXPECT_NE(blend.find(R"("blend" of "materials/blend.material3d")"), std::string::npos) << blend;

    write("materials/stencil.material3d", R"({"stencil": {"reference": 256}})");
    const std::string stencil = failLoad("materials/stencil.material3d");
    EXPECT_NE(stencil.find("reference"), std::string::npos) << stencil;
    write("materials/faces.material3d", R"({"stencil": {"backFaces": {"reference": 1}}})");
    EXPECT_NE(failLoad("materials/faces.material3d").find(R"(has the unknown key "reference")"), std::string::npos) << failLoad("materials/faces.material3d");

    write("materials/planes.material3d", R"({"clipPlanes": [{"normal": [0, 0, 0]}]})");
    const std::string planes = failLoad("materials/planes.material3d");
    EXPECT_NE(planes.find("needs a direction, whose numbers are not all 0"), std::string::npos) << planes;

    write("materials/values.material3d", R"({"values": {"glow_color": [1, 0, 0, 1]}})");
    EXPECT_NE(failLoad("materials/values.material3d").find(R"(so the material names its "shader")"), std::string::npos);

    write("materials/uniform.material3d", R"({"shader": "shaders/glow.shader", "values": {"glow": 2}})");
    const std::string uniform = failLoad("materials/uniform.material3d");
    EXPECT_EQ(uniform.find(R"(The material file "materials/uniform.material3d" makes no material.)"), 0U) << uniform;
}

// Every handle of the material shows the new file, and a file that no longer reads keeps the material as it was and fails its reload with the sentence that names the key.
TEST_F(MaterialFile3DTest, ChangesInPlaceWhenItsFileReloads) {
    write("materials/paint.material3d", R"({"metallic": 1, "shader": "shaders/glow.shader", "values": {"glow_color": [1, 0, 0, 1]}})");
    const Material3D material = load("materials/paint.material3d");
    const std::uint32_t version = material.getVersion();

    write("materials/paint.material3d", R"({"metallic": 0.5, "baseColorTexture": "textures/crate.png"})");
    EXPECT_EQ(fixture.engine().getAssets().reload("materials/paint.material3d"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_FLOAT_EQ(material.getOptions().metallic, 0.5F);
    EXPECT_TRUE(material.getOptions().baseColorTexture.isValid());
    EXPECT_FALSE(material.hasShader());
    EXPECT_GT(material.getVersion(), version);

    write("materials/paint.material3d", R"({"metallic": "shiny"})");
    EXPECT_THROW(static_cast<void>(fixture.engine().getAssets().reload("materials/paint.material3d")), std::invalid_argument);
    EXPECT_FLOAT_EQ(material.getOptions().metallic, 0.5F);
}

} // namespace haylen::graphics3d
