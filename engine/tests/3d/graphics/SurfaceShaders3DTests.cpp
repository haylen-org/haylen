#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/WaterExclusions3D.hpp"
#include "haylen/3d/graphics/WaterWaves3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/plugins/Graphics3DPlugin.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// The surface shaders of the engine, which apps give their materials through `Shaders3D::getSurface`: each one draws through every pass of a view on the surface contract, the water takes the waves of the physics and the foliage takes a wind.
class SurfaceShaders3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 2.0F, 10.0F};
    }

    [[nodiscard]] const Shaders3D& getShaders() {
        return fixture.engine().getService<plugins::Graphics3DPlugin>().getShaders();
    }

    [[nodiscard]] gpu::NullDevice& getGpu() {
        return fixture.device().getGpu();
    }

    // A quad with every attribute that the surfaces of the engine read, whose tangents give a trail its direction and half width.
    [[nodiscard]] Mesh3D makeQuad() {
        MeshData3D data;
        data.positions = {{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {0.5F, 1.0F, 0.0F}, {-0.5F, 1.0F, 0.0F}};
        data.normals.assign(4, {0.0F, 0.0F, 1.0F});
        data.tangents.assign(4, {1.0F, 0.0F, 0.0F, 0.1F});
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        data.colors.assign(4, math::Color::white());
        data.indices = {0, 1, 2, 0, 2, 3};
        return Mesh3D::create(fixture.engine().getGraphics(), data);
    }

    // The terrain reads the colors and normals of its layers from texture arrays, which an app always gives it, and the other textures of the surfaces take the white texture.
    [[nodiscard]] Material3D makeMaterial(std::string_view surface) {
        Material3D::Options options;
        options.shader = getShaders().getSurface(surface);
        options.alphaMode = surface == "trail" ? Material3D::AlphaMode::Blend : Material3D::AlphaMode::Opaque;
        Material3D material = Material3D::create(options);
        if (surface == "terrain") {
            graphics::Device& device = fixture.engine().getGraphics();
            const graphics::Device::TextureData layers{.type = gpu::Device::TextureType::Array, .width = 4, .height = 4, .layers = 2};
            material.setTexture("terrain_colors", device.createTexture(layers, math::Color::white()));
            material.setTexture("terrain_normals", device.createTexture(layers, math::Color{0.5F, 0.5F, 1.0F, 1.0F}));
        }

        return material;
    }

    // Whether a point of the world lies inside a box of the rows that the water surface takes, as the shader tests it.
    [[nodiscard]] static bool isInsideBox(const std::vector<float>& rows, std::size_t box, math::Vec3 point) {
        std::array<float, 3> place{};
        for (std::size_t axis = 0; axis < place.size(); ++axis) {
            const float* row = rows.data() + (box * 3 + axis) * 4;
            place[axis] = row[0] * point.x + row[1] * point.y + row[2] * point.z + row[3];
        }

        return std::max({std::abs(place[0]), std::abs(place[1]), std::abs(place[2])}) < 1.0F;
    }

    void renderWorldEachFrame() {
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
            engine.getService<plugins::Graphics3DPlugin>().getRenderer().render(world, camera);
        }));
        // clang-format on
    }

    // A surface shader of an app as a person writes it and then edits it while the app runs, where the edit puts a new uniform before the color, so its block lays the color out at another place.
    // clang-format off
    static constexpr const char* kGlowSource = R"(@include haylen/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=6) uniform glow3d_material {
    vec4 glow_color;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = glow_color.rgb;
}
@end

@variants surface3d [uv] [color]
)";
    static constexpr const char* kEditedGlowSource = R"(@include haylen/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
layout(binding=6) uniform glow3d_material {
    vec4 glow_strength;
    vec4 glow_color;
};

void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.base_color = glow_color.rgb;
    s.emission = glow_color.rgb * glow_strength.x;
}
@end

@variants surface3d [uv] [color]
)";
    // A surface shader that moves the points it shows toward the eye of each pass and writes their depth, which declares `fragdepth` in every variant.
    static constexpr const char* kMovedSource = R"(@include haylen/surface3d.glsl

@block surface_vertex
void haylen_vertex(inout HaylenVertex v) {
}
@end

@block surface_fragment
void haylen_surface(HaylenFragment f, inout HaylenSurface s) {
    s.position = f.world_position - f.ray_direction * 0.1;
}
@end

@variants surface3d [normal] [uv] [color] (fragdepth)
@variants surface3d (caster) [normal] (fragdepth)
)";
    // clang-format on

    // The floats of each draw block that the draws of the last frame fed their programs.
    [[nodiscard]] std::vector<std::vector<float>> getLastDrawBlocks() {
        std::vector<std::vector<float>> blocks;
        for (const gpu::NullDevice::DrawRecord& draw : getGpu().getLastDraws()) {
            for (const auto& [slot, bytes] : draw.uniforms) {
                if (slot == kDrawBlock) {
                    std::vector<float>& values = blocks.emplace_back(bytes.size() / sizeof(float));
                    std::memcpy(values.data(), bytes.data(), values.size() * sizeof(float));
                }
            }
        }

        return blocks;
    }

    // The floats of the material block that the last draw of the last frame fed its program.
    [[nodiscard]] std::vector<float> getLastMaterialBlock() {
        std::vector<float> values;
        for (const gpu::NullDevice::DrawRecord& draw : getGpu().getLastDraws()) {
            for (const auto& [slot, bytes] : draw.uniforms) {
                if (slot == kMaterialBlock) {
                    values.resize(bytes.size() / sizeof(float));
                    std::memcpy(values.data(), bytes.data(), values.size() * sizeof(float));
                }
            }
        }

        return values;
    }

    static constexpr int kDrawBlock = 2;
    static constexpr int kMaterialBlock = 6;

    test::EngineFixture fixture;
    Camera3D camera;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
};

// Every surface shader of the engine draws in a lit view with a light that casts shadows, so each holds the variants of the views and of the shadow maps that the contract declares, and the trail, which blends, casts into the transmittance map.
TEST_F(SurfaceShaders3DTest, EverySurfaceDrawsInALitViewWithShadows) {
    const Mesh3D quad = makeQuad();
    for (const auto& [name, package] : Shaders3D::kSurfaces) {
        static_cast<void>(world->add({.mesh = quad, .materials = {makeMaterial(name)}}));
    }

    static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true}));
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));

    int draws = 0;
    for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
        draws += pass.draws;
    }

    EXPECT_GE(draws, static_cast<int>(Shaders3D::kSurfaces.size()) * 2 - 1);
}

// Every surface shader of the engine draws in a lit view whose lights soften their shadows by the size of their source, through the moments of their depths or both at once, so each holds the variants of the soft filters and its caster writes the moments, while the trail, which blends, casts into the transmittance map under every filter.
TEST_F(SurfaceShaders3DTest, EverySurfaceDrawsUnderTheSoftFiltersOfItsShadows) {
    using Filter = RenderWorld3D::ShadowFilter;
    const Mesh3D quad = makeQuad();
    const std::array<std::array<Filter, 2>, 4> cases{{{Filter::Pcss, Filter::Pcf}, {Filter::Vsm, Filter::Pcf}, {Filter::Evsm, Filter::Pcf}, {Filter::Pcss, Filter::Vsm}}};
    renderWorldEachFrame();
    for (const auto& [sunFilter, spotFilter] : cases) {
        world = std::make_shared<RenderWorld3D>();
        for (const auto& [name, package] : Shaders3D::kSurfaces) {
            static_cast<void>(world->add({.mesh = quad, .materials = {makeMaterial(name)}}));
        }

        static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true, .shadowFilter = sunFilter}));
        static_cast<void>(world->addLight({.type = RenderWorld3D::LightType::Spot, .position = {0.0F, 3.0F, 1.0F}, .range = 10.0F, .castsShadows = true, .shadowFilter = spotFilter}));
        ASSERT_NO_THROW(fixture.frames(2));

        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            draws += pass.draws;
        }

        EXPECT_GE(draws, static_cast<int>(Shaders3D::kSurfaces.size()) * 2 - 1);
    }
}

// The vertex hook of a surface shader may move its vertices with the time of its world, as the wind moves the foliage, so the tile of a spot light that sees such a caster draws again in every frame instead of keeping its depths.
TEST_F(SurfaceShaders3DTest, DrawsTheShadowTilesOfHookedCastersInEveryFrame) {
    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {makeMaterial("foliage")}}));
    static_cast<void>(world->addLight({.type = RenderWorld3D::LightType::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));

    const Renderer3D::Stats& stats = fixture.engine().getService<plugins::Graphics3DPlugin>().getRenderer().getStats();
    EXPECT_EQ(stats.shadowTiles, 1U);
    EXPECT_EQ(stats.shadowTilesCached, 0U);
}

// Every variant of a surface shader that an app compiles with the shader library of the engine shares the library of the standard surface.
TEST_F(SurfaceShaders3DTest, AnAppSurfaceSharesTheLibraryOfTheStandardSurfaceInEveryVariant) {
    const std::array<graphics::Shader, 1> standard{getShaders().get("mesh3d")};
    const graphics::Shader glow = graphics::Shader::parse(test::MaterialShaders::compile("glow", kGlowSource));
    using Features = std::vector<std::string_view>;
    for (const Features& features : {Features{}, Features{"uv"}, Features{"color"}, Features{"uv", "color"}}) {
        const std::optional<std::string> variant = glow.findVariant("surface3d", features);
        ASSERT_TRUE(variant.has_value());
        EXPECT_TRUE(glow.sharesLibraryWith(fixture.engine().getGraphics(), *variant, standard)) << *variant;
    }
}

// A surface shader compiled with another version of the shader library, here one whose draw block the library has since made smaller, fails at its first draw with the sentence that names it and says to compile it again, where a draw that reached the device would have broken the contract of the device on the size of the block first.
TEST_F(SurfaceShaders3DTest, RefusesASurfaceShaderCompiledWithAnotherVersionOfTheLibrary) {
    const std::vector<std::uint8_t> compiled = test::MaterialShaders::compile("stale", kGlowSource);
    fixture.package().setFile("content/shaders/stale.shader", test::MaterialShaders::withGrownLibraryBlock(compiled, "haylen_surface_draw", 16));
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/stale.shader");

    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {Material3D::create({.model = Material3D::Model::Unlit, .shader = shader})}}));
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The shader \"stale\" was compiled with another version of the shader library. Compile it again with \"haylen app shaders\".");
}

TEST_F(SurfaceShaders3DTest, RefusesASurfaceThatTheEngineDoesNotHaveAndNamesTheOnesItHas) {
    try {
        static_cast<void>(getShaders().getSurface("lava"));
        FAIL() << "The surface was not refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The engine has no surface shader \"lava\". The surface shaders are \"foliage\", \"impostor\", \"particle\", \"terrain\", \"trail\" and \"water\".");
    }
}

// The water takes the constants of the waves that the buoyancy of the physics evaluates, and keeps the time of the write before for its motion vectors.
TEST_F(SurfaceShaders3DTest, WaterTakesTheWavesOfThePhysicsAndKeepsTheTimeBefore) {
    Material3D water = makeMaterial("water");
    const math::GerstnerWaves3D waves({{.direction = {3.0F, 4.0F}, .wavelength = 8.0F, .amplitude = 0.5F, .steepness = 0.6F, .phase = 0.25F}, {.direction = {-1.0F, 0.0F}, .wavelength = 20.0F, .amplitude = 1.0F, .steepness = 0.2F}});
    WaterWaves3D::write(water, waves, 2.0F);
    WaterWaves3D::write(water, waves, 2.5F);

    const std::vector<float> header = water.get("water_count");
    EXPECT_FLOAT_EQ(header[0], 2.0F);
    EXPECT_FLOAT_EQ(header[1], 2.5F);
    EXPECT_FLOAT_EQ(header[2], 2.0F);

    // The first wave travels along its direction, with the frequency that deep water gives its length and its share of the steepness of both waves.
    const std::vector<float> rows = water.get("water_waves");
    const float number = math::Math::kTau / 8.0F;
    const float sharpness = 0.6F / (number * 0.5F * 2.0F);
    EXPECT_FLOAT_EQ(rows[0], 0.6F);
    EXPECT_FLOAT_EQ(rows[1], 0.8F);
    EXPECT_FLOAT_EQ(rows[2], number);
    EXPECT_FLOAT_EQ(rows[3], std::sqrt(math::Math::kStandardGravity * number));
    EXPECT_FLOAT_EQ(rows[4], 0.5F);
    EXPECT_FLOAT_EQ(rows[5], sharpness * 0.5F);
    EXPECT_FLOAT_EQ(rows[6], 0.25F);
    EXPECT_FLOAT_EQ(rows[7], sharpness * number * 0.5F);

    // The surface at a point of the grid of the shader rises as the physics says it does.
    const math::Vec3 moved = waves.getDisplacement({1.0F, 2.0F}, 2.5F);
    float height = 0.0F;
    for (std::size_t wave = 0; wave < 2; ++wave) {
        const float* row = rows.data() + wave * 8;
        height += row[4] * std::sin(row[2] * (row[0] * 1.0F + row[1] * 2.0F) - row[3] * 2.5F + row[6]);
    }

    EXPECT_NEAR(height, moved.y, 1e-5F);
}

TEST_F(SurfaceShaders3DTest, RefusesWavesForAMaterialWithoutWaterAndMoreWavesThanTheShaderDraws) {
    Material3D foliage = makeMaterial("foliage");
    EXPECT_THROW(WaterWaves3D::write(foliage, math::GerstnerWaves3D({{}}), 0.0F), std::invalid_argument);

    Material3D water = makeMaterial("water");
    const std::vector<math::GerstnerWaves3D::Wave> many(WaterWaves3D::kMaxWaves + 1);
    EXPECT_THROW(WaterWaves3D::write(water, math::GerstnerWaves3D(many), 0.0F), std::invalid_argument);
}

// Each box that keeps the water out reaches the shader as three rows that take a point of the world into the box, which spans -1 to 1 on each axis, so a point is cut away exactly where it lies inside the box however the box turns.
TEST_F(SurfaceShaders3DTest, WaterTakesTheBoxesThatKeepItOutAsRowsIntoEachBox) {
    Material3D water = makeMaterial("water");
    const math::Quat turn = math::Quat::fromAxisAngle(math::Vec3::up(), math::Math::kPi * 0.5F);
    const std::array boxes{math::Obb{.center = {1.0F, 2.0F, 3.0F}, .rotation = math::Quat::identity(), .halfExtents = {0.5F, 1.0F, 2.0F}}, math::Obb{.center = {-4.0F, 0.0F, 0.0F}, .rotation = turn, .halfExtents = {1.0F, 0.5F, 0.25F}}};
    WaterExclusions3D::write(water, boxes);

    EXPECT_FLOAT_EQ(water.get("water_exclusion_count")[0], 2.0F);
    const std::vector<float> rows = water.get("water_exclusions");
    ASSERT_EQ(rows.size(), WaterExclusions3D::kMaxBoxes * 12);
    EXPECT_TRUE(isInsideBox(rows, 0, {1.4F, 2.9F, 1.1F}));
    EXPECT_FALSE(isInsideBox(rows, 0, {1.6F, 2.0F, 3.0F}));
    // The second box turns a quarter around up, so its long side runs along z of the world and its short side along x.
    EXPECT_TRUE(isInsideBox(rows, 1, {-4.0F, 0.0F, 0.9F}));
    EXPECT_FALSE(isInsideBox(rows, 1, {-4.9F, 0.0F, 0.0F}));
    EXPECT_NEAR(rows[12 + 3], 0.0F, 1.0e-5F);

    WaterExclusions3D::write(water, {});
    EXPECT_FLOAT_EQ(water.get("water_exclusion_count")[0], 0.0F);
}

TEST_F(SurfaceShaders3DTest, RefusesBoxesForAMaterialWithoutWaterAndBoxesThatHoldNothing) {
    const math::Obb box{.center = {}, .rotation = math::Quat::identity(), .halfExtents = {1.0F, 1.0F, 1.0F}};
    Material3D foliage = makeMaterial("foliage");
    EXPECT_THROW(WaterExclusions3D::write(foliage, std::array{box}), std::invalid_argument);

    Material3D water = makeMaterial("water");
    const std::vector<math::Obb> many(WaterExclusions3D::kMaxBoxes + 1, box);
    EXPECT_THROW(WaterExclusions3D::write(water, many), std::invalid_argument);
    math::Obb flat = box;
    flat.halfExtents.y = 0.0F;
    EXPECT_THROW(WaterExclusions3D::write(water, std::array{flat}), std::invalid_argument);
    math::Obb lost = box;
    lost.center.x = std::nanf("");
    EXPECT_THROW(WaterExclusions3D::write(water, std::array{lost}), std::invalid_argument);
}

// The wind blows along the ground whatever the height of its direction, and each bender reaches the shader as its center and radius.
TEST_F(SurfaceShaders3DTest, FoliageTakesTheWindOnTheGroundAndItsBenders) {
    Material3D foliage = makeMaterial("foliage");
    Wind3D wind;
    wind.direction = {3.0F, 5.0F, 4.0F};
    wind.strength = 0.4F;
    wind.benders[1] = {.center = {1.0F, 0.0F, 2.0F}, .radius = 0.75F};
    wind.writeTo(foliage);

    const std::vector<float> direction = foliage.get("wind_direction");
    EXPECT_FLOAT_EQ(direction[0], 0.6F);
    EXPECT_FLOAT_EQ(direction[1], 0.0F);
    EXPECT_FLOAT_EQ(direction[2], 0.8F);
    EXPECT_FLOAT_EQ(direction[3], 0.4F);

    const std::vector<float> benders = foliage.get("wind_benders");
    EXPECT_FLOAT_EQ(benders[3], 0.0F);
    EXPECT_FLOAT_EQ(benders[4], 1.0F);
    EXPECT_FLOAT_EQ(benders[6], 2.0F);
    EXPECT_FLOAT_EQ(benders[7], 0.75F);

    wind.flutter = 2.0F;
    EXPECT_THROW(wind.writeTo(foliage), std::invalid_argument);
}

// An impostor stands on its root, so a copy placed on the ground shows its whole height above it.
TEST_F(SurfaceShaders3DTest, TheQuadOfAnImpostorStandsOnItsRoot) {
    const MeshData3D quad = Impostor3D::makeQuad();
    const auto [box, sphere] = MeshData3D::computeBounds(quad.positions);
    EXPECT_FLOAT_EQ(box.min.y, 0.0F);
    EXPECT_FLOAT_EQ(box.max.y, 1.0F);
    EXPECT_FLOAT_EQ(box.min.x, -0.5F);
    EXPECT_FLOAT_EQ(box.max.x, 0.5F);
}

// A surface shader that a person edits while the app runs reloads in place: its materials keep the values that still fit its uniforms, lay them out as its new blocks do and draw with its new programs from the next frame, and a reload that fails keeps the last good shader drawing.
TEST_F(SurfaceShaders3DTest, ReloadsTheSurfaceShaderOfAMaterialInPlace) {
    const std::vector<std::uint8_t> written = test::MaterialShaders::compile("glow", kGlowSource);
    const std::vector<std::uint8_t> edited = test::MaterialShaders::compile("glow", kEditedGlowSource);
    fixture.package().setFile("content/shaders/glow.shader", written);
    assets::Manager& assets = fixture.engine().getAssets();
    const graphics::Shader shader = assets.load<graphics::Shader>("shader", "shaders/glow.shader");
    Material3D material = Material3D::create({.model = Material3D::Model::Unlit, .shader = shader});
    const std::array<float, 4> color{0.25F, 0.5F, 0.75F, 1.0F};
    material.set("glow_color", std::span<const float>(color));
    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {material}}));
    renderWorldEachFrame();
    getGpu().setRecordingDraws(true);
    ASSERT_NO_THROW(fixture.frames(2));
    EXPECT_EQ(getLastMaterialBlock(), (std::vector<float>{0.25F, 0.5F, 0.75F, 1.0F}));

    fixture.package().setFile("content/shaders/glow.shader", edited);
    EXPECT_EQ(assets.reload("shaders/glow.shader"), (assets::Manager::Reload{.inPlace = 1}));
    EXPECT_EQ(shader.getVersion(), 2U);
    EXPECT_EQ(material.get("glow_color"), (std::vector<float>{0.25F, 0.5F, 0.75F, 1.0F}));
    ASSERT_NO_THROW(fixture.frames(2));
    EXPECT_EQ(getLastMaterialBlock(), (std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.25F, 0.5F, 0.75F, 1.0F}));

    fixture.package().setFile("content/shaders/glow.shader", test::TestFiles::bytes("{}"));
    EXPECT_THROW((void)assets.reload("shaders/glow.shader"), std::invalid_argument);
    EXPECT_EQ(shader.getVersion(), 2U);
    ASSERT_NO_THROW(fixture.frames(2));
    EXPECT_EQ(getLastMaterialBlock(), (std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.25F, 0.5F, 0.75F, 1.0F}));
}

// A surface shader that writes the depth of the points it moves draws with the variants of `fragdepth` in every pass, and its draws take the rows of the matrix of the pass that give the w and the depth of a point and the eye of the pass: the camera of the view, and the direction of the sun along the parallel rays of its shadow map.
TEST_F(SurfaceShaders3DTest, GivesASurfaceThatWritesItsDepthTheDepthAndTheEyeOfEachPass) {
    fixture.package().setFile("content/shaders/moved.shader", test::MaterialShaders::compile("moved", kMovedSource));
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/moved.shader");
    const std::vector<std::string_view> features = shader.getFeatures();
    EXPECT_NE(std::ranges::find(features, "fragdepth"), features.end());
    EXPECT_EQ(std::ranges::find(features, "lit"), features.end()) << "A feature that no variant takes is no feature of the package.";

    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {Material3D::create({.model = Material3D::Model::Unlit, .shader = shader})}}));
    const math::Vec3 sun = math::Vec3{0.3F, -1.0F, -0.2F}.getNormalized();
    static_cast<void>(world->addLight({.direction = sun, .castsShadows = true}));
    camera.position = {0.0F, 0.0F, 4.0F};
    renderWorldEachFrame();
    getGpu().setRecordingDraws(true);
    ASSERT_NO_THROW(fixture.frames(2));

    // The block holds the settings, the eye, the depth numbers and the outline, then the row of the depth, the row of the w and the eye of the pass.
    // clang-format off
    const auto apply = [](const std::vector<float>& block, std::size_t row, math::Vec3 point) {
        return block[row] * point.x + block[row + 1] * point.y + block[row + 2] * point.z + block[row + 3];
    };
    // clang-format on
    bool seenFromCamera = false;
    bool seenFromSun = false;
    for (const std::vector<float>& block : getLastDrawBlocks()) {
        ASSERT_EQ(block.size(), 28U);
        if (block[27] == 1.0F) {
            seenFromCamera = true;
            EXPECT_NEAR(block[24], 0.0F, 1e-3F);
            EXPECT_NEAR(block[25], 0.0F, 1e-3F);
            EXPECT_NEAR(block[26], 4.0F, 1e-3F);
            EXPECT_NEAR(apply(block, 20, {0.0F, 0.0F, 2.0F}), 2.0F, 1e-3F) << "The w of a point is its distance along the camera.";

            const math::Vec3 nearPoint{0.0F, 0.0F, 4.0F - camera.nearPlane};
            const math::Vec3 farPoint{0.0F, 0.0F, 4.0F - camera.farPlane};
            const float nearDepth = apply(block, 16, nearPoint) / apply(block, 20, nearPoint);
            const float farDepth = apply(block, 16, farPoint) / apply(block, 20, farPoint);
            EXPECT_NEAR(std::min(nearDepth, farDepth), 0.0F, 1e-3F) << "The depth of a point runs from 0 to 1 in the framebuffer of every device.";
            EXPECT_NEAR(std::max(nearDepth, farDepth), 1.0F, 1e-3F);
        } else if (block[27] == 0.0F) {
            seenFromSun = true;
            EXPECT_NEAR(block[24], sun.x, 1e-3F);
            EXPECT_NEAR(block[25], sun.y, 1e-3F);
            EXPECT_NEAR(block[26], sun.z, 1e-3F);
        }
    }

    EXPECT_TRUE(seenFromCamera);
    EXPECT_TRUE(seenFromSun);
}

} // namespace haylen::graphics3d
