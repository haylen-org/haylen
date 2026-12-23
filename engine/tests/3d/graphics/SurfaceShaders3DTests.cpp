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
#include "haylen/3d/graphics/Bend3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Fur3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Impostor3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Parameters3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/graphics/WaterExclusions3D.hpp"
#include "haylen/3d/graphics/WaterWaves3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/GerstnerWaves3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Obb3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Spline3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// The surface shaders of the engine, which apps give their materials through `Shaders3D::getSurface`: each one draws through every pass of a view on the surface contract, the water takes the waves of the physics, the foliage takes a wind and the bend takes a curve.
class SurfaceShaders3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        camera.position = {0.0F, 2.0F, 10.0F};
    }

    [[nodiscard]] const Shaders3D& getShaders() {
        return fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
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
        if (surface == "trail") {
            options.alphaMode = Material3D::AlphaMode::Blend;
        } else if (surface == "energy") {
            options.model = Material3D::Model::Unlit;
        } else if (surface == "fur") {
            options.alphaMode = Material3D::AlphaMode::Mask;
            options.shells = 8;
        }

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
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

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
    using Filter = lighting3d::Light3D::ShadowFilter;
    const Mesh3D quad = makeQuad();
    const std::array<std::array<Filter, 2>, 4> cases{{{Filter::Pcss, Filter::Pcf}, {Filter::Vsm, Filter::Pcf}, {Filter::Evsm, Filter::Pcf}, {Filter::Pcss, Filter::Vsm}}};
    renderWorldEachFrame();
    for (const auto& [sunFilter, spotFilter] : cases) {
        world = std::make_shared<RenderWorld3D>();
        for (const auto& [name, package] : Shaders3D::kSurfaces) {
            static_cast<void>(world->add({.mesh = quad, .materials = {makeMaterial(name)}}));
        }

        static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true, .shadowFilter = sunFilter}));
        static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 1.0F}, .range = 10.0F, .castsShadows = true, .shadowFilter = spotFilter}));
        ASSERT_NO_THROW(fixture.frames(2));

        int draws = 0;
        for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
            draws += pass.draws;
        }

        EXPECT_GE(draws, static_cast<int>(Shaders3D::kSurfaces.size()) * 2 - 1);
    }
}

// A sky takes most of a view and its shader draws no depth alone, so it hides no copy of a large batch from the GPU, which still culls them, and leaves no depth in a render target that keeps the depth of its views.
TEST_F(SurfaceShaders3DTest, DrawsASkyThatHasNoCasterBehindALargeBatch) {
    const graphics::Shader sky = graphics::Shader::parse(test::MaterialShaders::read("surface-sky"));
    const Mesh3D dome = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::sphere({.radius = 50.0F}));
    static_cast<void>(world->add({.mesh = dome, .materials = {Material3D::create({.model = Material3D::Model::Unlit, .doubleSided = true, .shader = sky})}, .castsShadows = false}));

    const MeshInstance3D grass = world->add({.mesh = makeQuad(), .materials = {Material3D::create()}});
    std::vector<math::Mat4> copies;
    for (int copy = 0; copy < 1000; ++copy) {
        copies.push_back(math::Mat4::compose({static_cast<float>(copy % 40) - 20.0F, 0.0F, -static_cast<float>(copy / 40)}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    }

    world->setBatch(grass, copies);
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(64, 64, {}, {.depthFormat = gpu::Device::PixelFormat::Depth32Float, .depthTexture = true});
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this, &target](core::Engine& engine) {
        engine.getFrameComposer().beginCapture(target);
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
        engine.getFrameComposer().endCapture();
    }));
    // clang-format on
    fixture.frames(3);
    ASSERT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
    EXPECT_EQ(fixture.engine().getService<graphics3d::Renderer3D>().getStats().testedCopies, 1000U);

    // The only pass without colors writes the depth of the target, where the batch draws alone.
    std::vector<int> draws;
    for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
        if (pass.colors == 0 && !pass.swapchain) {
            draws.push_back(pass.draws);
        }
    }

    EXPECT_EQ(draws, std::vector<int>{1});
}

// A sky whose instance casts shadows as every instance does by default stops at the first shadow map with the sentence that says how a sky casts none.
TEST_F(SurfaceShaders3DTest, TellsASkyInAShadowMapHowToCastNoShadow) {
    const graphics::Shader sky = graphics::Shader::parse(test::MaterialShaders::read("surface-sky"));
    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {Material3D::create({.model = Material3D::Model::Unlit, .shader = sky})}}));
    static_cast<void>(world->addLight({.direction = {0.3F, -1.0F, -0.2F}, .castsShadows = true}));
    renderWorldEachFrame();
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_NE(std::string_view(fixture.engine().getError()->what()).find("If the surface should cast no shadow, such as a sky, set \"castsShadows\" to \"false\" on its instance."), std::string_view::npos) << fixture.engine().getError()->what();
}

// The vertex hook of a surface shader may move its vertices with the time of its world, as the wind moves the foliage, so the tile of a spot light that sees such a caster draws again in every frame instead of keeping its depths.
TEST_F(SurfaceShaders3DTest, DrawsTheShadowTilesOfHookedCastersInEveryFrame) {
    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {makeMaterial("foliage")}}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 3.0F, 0.0F}, .range = 10.0F, .castsShadows = true}));
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));

    const Renderer3D::Stats& stats = fixture.engine().getService<graphics3d::Renderer3D>().getStats();
    EXPECT_EQ(stats.shadowTiles, 1U);
    EXPECT_EQ(stats.shadowTilesCached, 0U);
}

// Every variant of a surface shader that an app compiles with the shader library of the engine shares the library of the standard surface.
TEST_F(SurfaceShaders3DTest, AnAppSurfaceSharesTheLibraryOfTheStandardSurfaceInEveryVariant) {
    const std::array<graphics::Shader, 1> standard{getShaders().get("mesh3d")};
    const graphics::Shader glow = graphics::Shader::parse(test::MaterialShaders::read("surface-glow"));
    using Features = std::vector<std::string_view>;
    for (const Features& features : {Features{}, Features{"uv"}, Features{"color"}, Features{"uv", "color"}}) {
        const std::optional<std::string> variant = glow.findVariant("surface3d", features);
        ASSERT_TRUE(variant.has_value());
        EXPECT_TRUE(glow.sharesLibraryWith(fixture.engine().getGraphics(), *variant, standard)) << *variant;
    }
}

// A surface shader of an app may read the attributes of its instances, a block of the shader library that no surface of the engine reads.
TEST_F(SurfaceShaders3DTest, DrawsAnAppSurfaceThatReadsTheAttributesOfItsInstances) {
    const graphics::Shader shader = graphics::Shader::parse(test::MaterialShaders::read("surface-attributes"));
    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {Material3D::create({.model = Material3D::Model::Unlit, .shader = shader})}}));
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));
    EXPECT_EQ(fixture.engine().getError(), nullptr) << fixture.engine().getError()->what();
}

// A surface shader compiled with another version of the shader library, here one whose draw block the library has since made smaller, fails at its first draw with the sentence that names it and says to compile it again, where a draw that reached the device would have broken the contract of the device on the size of the block first.
TEST_F(SurfaceShaders3DTest, RefusesASurfaceShaderCompiledWithAnotherVersionOfTheLibrary) {
    const std::vector<std::uint8_t> compiled = test::MaterialShaders::read("surface-glow");
    fixture.package().setFile("content/shaders/surface-glow.shader", test::MaterialShaders::withGrownLibraryBlock(compiled, "haylen_surface_draw", 16));
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/surface-glow.shader");

    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {Material3D::create({.model = Material3D::Model::Unlit, .shader = shader})}}));
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_STREQ(fixture.engine().getError()->what(), "The shader \"surface-glow\" was compiled with another version of the shader library. Run the app with \"haylen app run\", which compiles its shaders again.");
}

TEST_F(SurfaceShaders3DTest, RefusesASurfaceThatTheEngineDoesNotHaveAndNamesTheOnesItHas) {
    try {
        static_cast<void>(getShaders().getSurface("lava"));
        FAIL() << "The surface was not refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The engine has no surface shader \"lava\". The surface shaders are \"bend\", \"effects\", \"energy\", \"foliage\", \"fur\", \"impostor\", \"particle\", \"retro\", \"terrain\", \"trail\", \"vertexAnimation\" and \"water\".");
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
    const std::array boxes{math::Obb3D{.center = {1.0F, 2.0F, 3.0F}, .rotation = math::Quat::identity(), .halfExtents = {0.5F, 1.0F, 2.0F}}, math::Obb3D{.center = {-4.0F, 0.0F, 0.0F}, .rotation = turn, .halfExtents = {1.0F, 0.5F, 0.25F}}};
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
    const math::Obb3D box{.center = {}, .rotation = math::Quat::identity(), .halfExtents = {1.0F, 1.0F, 1.0F}};
    Material3D foliage = makeMaterial("foliage");
    EXPECT_THROW(WaterExclusions3D::write(foliage, std::array{box}), std::invalid_argument);

    Material3D water = makeMaterial("water");
    const std::vector<math::Obb3D> many(WaterExclusions3D::kMaxBoxes + 1, box);
    EXPECT_THROW(WaterExclusions3D::write(water, many), std::invalid_argument);
    math::Obb3D flat = box;
    flat.halfExtents.y = 0.0F;
    EXPECT_THROW(WaterExclusions3D::write(water, std::array{flat}), std::invalid_argument);
    math::Obb3D lost = box;
    lost.center.x = std::nanf("");
    EXPECT_THROW(WaterExclusions3D::write(water, std::array{lost}), std::invalid_argument);
}

// The water of a world whose origin moved shows the waves, the ripples and the foam of the same places: the height of the physics, the phase of a ripple and the cell of the noise at a point far from the zero of the world.
TEST_F(SurfaceShaders3DTest, WaterStaysInPlaceAsTheOriginMoves) {
    Material3D water = makeMaterial("water");
    water.set("water_surface", std::array{0.05F, 0.2F, 0.5F, 0.3F});
    const math::GerstnerWaves3D waves({{.direction = {3.0F, 4.0F}, .wavelength = 8.0F, .amplitude = 0.5F, .phase = 0.25F}});
    const math::DVec3 origin{4096.0, 0.0, -64.0};
    const math::Vec2 rest{3.25F, 1.5F};
    WaterWaves3D::write(water, waves, 2.0F, origin);

    const std::vector<float> row = water.get("water_waves");
    const float height = row[4] * std::sin(row[2] * (row[0] * rest.x + row[1] * rest.y) - row[3] * 2.0F + row[6]);
    EXPECT_NEAR(height, waves.getDisplacement({4099.25F, -62.5F}, 2.0F).y, 2e-3F);

    const std::vector<float> ripples = water.get("water_ripples");
    EXPECT_NEAR(std::cos(rest.x / 0.5F * 1.7F + ripples[0]), std::cos(4099.25 / 0.5 * static_cast<double>(1.7F)), 1e-4);

    const std::vector<float> cells = water.get("water_cells");
    const float place = rest.x / 0.5F * 5.3F + cells[6];
    const double distant = 4099.25 / 0.5 * static_cast<double>(5.3F);
    EXPECT_EQ(static_cast<double>(std::floor(place) + cells[4]), std::floor(distant));
    EXPECT_NEAR(place - std::floor(place), distant - std::floor(distant), 1e-3);
    EXPECT_THROW(WaterWaves3D::write(water, waves, 2.0F, {std::nan(""), 0.0, 0.0}), std::invalid_argument);
}

// The gusts pass a place of the world at the same time after the origin moved, also when the wind turned since, and the benders stay where they stand.
TEST_F(SurfaceShaders3DTest, WindStaysInPlaceAsTheOriginMoves) {
    Material3D foliage = makeMaterial("foliage");
    Wind3D wind{.direction = {3.0F, 0.0F, 4.0F}, .gustLength = 7.0F};
    wind.benders[0] = {.center = {4100.0F, 0.0F, 3.0F}, .radius = 1.0F};
    const math::DVec3 offset{4096.0, 0.0, 128.0};
    wind.shiftOrigin(offset);
    wind.writeTo(foliage);

    const double before = (4099.0 * 0.6 + 130.0 * 0.8) / 7.0;
    const double after = (3.0 * 0.6 + 2.0 * 0.8) / 7.0 + static_cast<double>(foliage.get("wind_phase")[0]);
    EXPECT_NEAR(std::remainder(after - before, 1.0), 0.0, 1e-3);
    EXPECT_FLOAT_EQ(foliage.get("wind_benders")[0], 4.0F);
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

// The bend writes the frames of its curve and its place, keeps the place before for its motion, and its box holds the mesh that the tools bend the same way.
TEST_F(SurfaceShaders3DTest, BendTakesTheFramesOfACurveAndBoundsTheBentMesh) {
    Material3D pipe = makeMaterial("bend");
    const math::Spline3D curve({{0.0F, 0.0F, 0.0F}, {2.0F, 1.0F, -3.0F}, {6.0F, 0.0F, -5.0F}});
    const MeshData3D beam = MeshTools3D::tessellate(Primitives3D::box({.size = {0.4F, 0.4F, 2.0F}, .tangents = false}), 0.25F);
    static_cast<void>(Bend3D::write(pipe, beam.box, curve, {.offset = 1.0F}));
    const MeshTools3D::BendOptions moved{.offset = 1.5F};
    const math::Box3D box = Bend3D::write(pipe, beam.box, curve, moved);

    const std::vector<float> place = pipe.get("bend_place");
    EXPECT_FLOAT_EQ(place[2], 1.5F);
    EXPECT_FLOAT_EQ(place[3], curve.getLength());
    EXPECT_FLOAT_EQ(pipe.get("bend_before")[2], 1.0F);
    const std::vector<float> points = pipe.get("bend_points");
    ASSERT_EQ(points.size(), Bend3D::kFrames * 4);
    EXPECT_NEAR(points[(Bend3D::kFrames - 1) * 4], 6.0F, 1e-3F);

    const math::Box3D bent = MeshTools3D::bend(beam, curve, moved).box;
    EXPECT_LE(box.min.x, bent.min.x);
    EXPECT_LE(box.min.y, bent.min.y);
    EXPECT_LE(box.min.z, bent.min.z);
    EXPECT_GE(box.max.x, bent.max.x);
    EXPECT_GE(box.max.y, bent.max.y);
    EXPECT_GE(box.max.z, bent.max.z);

    Material3D foliage = makeMaterial("foliage");
    EXPECT_THROW(static_cast<void>(Bend3D::write(foliage, beam.box, curve, moved)), std::invalid_argument);
}

// The wind of the scene reaches the parameters of the renderer, which the fur reads, with the numbers that a material of foliage takes, and a wind that a material refuses leaves them as they are.
TEST_F(SurfaceShaders3DTest, TheRendererKeepsTheWindOfTheScene) {
    Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    Wind3D wind{.direction = {0.0F, 0.0F, 2.0F}, .strength = 0.3F};
    wind.writeTo(renderer);
    const Parameters3D::Collection* collection = renderer.getParameters().find(Wind3D::kCollection);
    ASSERT_NE(collection, nullptr);
    ASSERT_EQ(collection->values.size(), 4U);
    EXPECT_EQ(collection->values[0].name, "wind_direction");
    EXPECT_EQ(collection->values[0].numbers, (std::vector<float>{0.0F, 0.0F, 1.0F, 0.3F}));

    wind.strength = -1.0F;
    EXPECT_THROW(wind.writeTo(renderer), std::invalid_argument);
    EXPECT_EQ(renderer.getParameters().find(Wind3D::kCollection)->values[0].numbers[3], 0.3F);
}

// A draw of fur holds the shells of every copy it draws, in the view and in the shadow map of the sun, on both tiers of the renderer: two instances in one draw, a batch of three copies in another.
TEST(SurfaceShaders3DTierTest, DrawsTheShellsOfFurInOneDrawForEveryCopyOfItsMesh) {
    // clang-format off
    const auto makePortable = [] {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxVertexStorageBuffers = 0;
        capabilities.maxFragmentStorageBuffers = 0;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    };
    // clang-format on
    Camera3D camera;
    camera.position = {0.0F, 2.0F, 10.0F};
    for (const Tier3D tier : {Tier3D::Modern, Tier3D::Portable}) {
        test::EngineFixture::Options options;
        if (tier == Tier3D::Portable) {
            options.gpuDevice = makePortable;
        }

        test::EngineFixture fixture({}, nullptr, options);
        ASSERT_TRUE(fixture.readShaders3D());
        core::Engine& engine = fixture.engine();
        ASSERT_EQ(engine.getService<graphics3d::Renderer3D>().getTier(), tier);
        MeshData3D data;
        data.positions = {{-0.5F, 0.0F, 0.0F}, {0.5F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        data.normals.assign(3, {0.0F, 0.0F, 1.0F});
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {0.5F, 0.0F}};
        data.indices = {0, 1, 2};
        const Mesh3D mesh = Mesh3D::create(engine.getGraphics(), data);
        const graphics::Shader shader = engine.getService<graphics3d::Graphics3DPlugin>().getShaders().getSurface("fur");
        const Material3D coat = Material3D::create({.alphaMode = Material3D::AlphaMode::Mask, .shells = 12, .shader = shader});
        const auto fluffy = std::make_shared<RenderWorld3D>();
        static_cast<void>(fluffy->add({.mesh = mesh, .materials = {coat}}));
        static_cast<void>(fluffy->add({.mesh = mesh, .materials = {coat}}));
        const std::array<math::Mat4, 3> copies{math::Mat4::identity(), math::Mat4::identity(), math::Mat4::identity()};
        fluffy->setBatch(fluffy->add({.mesh = mesh, .materials = {coat}}), copies);
        static_cast<void>(fluffy->addLight({.direction = math::Vec3{0.0F, -1.0F, -1.0F}.getNormalized(), .castsShadows = true}));

        // clang-format off
        engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&fluffy, &camera](core::Engine& drawn) {
            drawn.getService<graphics3d::Renderer3D>().render(fluffy, camera);
        }));
        // clang-format on
        auto& device = dynamic_cast<gpu::NullDevice&>(engine.getGraphics().getGpu());
        device.setRecordingDraws(true);
        ASSERT_NO_THROW(fixture.frames(2));

        int pairs = 0;
        int batches = 0;
        for (const gpu::NullDevice::DrawRecord& draw : device.getLastDraws()) {
            pairs += draw.vertices == 3 && draw.instances == 2 * 12 ? 1 : 0;
            batches += draw.vertices == 3 && draw.instances == 3 * 12 ? 1 : 0;
        }

        EXPECT_GE(pairs, 2);
        EXPECT_EQ(batches, pairs);
    }
}

TEST_F(SurfaceShaders3DTest, RefusesShellsThatNoSurfaceDrawsAndCoatsThatNoFurHas) {
    EXPECT_THROW(static_cast<void>(Material3D::create({.shells = 2})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.shells = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(Material3D::create({.shells = 4, .shader = getShaders().getSurface("foliage")})), std::invalid_argument);
    EXPECT_EQ(makeMaterial("foliage").getShells(), 0);

    Material3D coat = makeMaterial("fur");
    EXPECT_EQ(coat.getShells(), 8);
    Material3D::Options options = coat.getOptions();
    options.shells = Material3D::kMaxShells + 1;
    EXPECT_THROW(coat.setOptions(options), std::invalid_argument);

    Fur3D fur;
    fur.density = {30.0F, 40.0F};
    fur.writeTo(coat);
    EXPECT_FLOAT_EQ(coat.get("fur_strands")[1], 40.0F);
    fur.thickness = 1.5F;
    EXPECT_THROW(fur.writeTo(coat), std::invalid_argument);
    fur.thickness = 0.5F;
    fur.length = -1.0F;
    EXPECT_THROW(fur.writeTo(coat), std::invalid_argument);

    Material3D foliage = makeMaterial("foliage");
    EXPECT_THROW(Fur3D{}.writeTo(foliage), std::invalid_argument);
    Material3D solid = Material3D::create({.shader = getShaders().getSurface("fur")});
    EXPECT_THROW(Fur3D{}.writeTo(solid), std::invalid_argument);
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
    const std::vector<std::uint8_t> written = test::MaterialShaders::read("surface-glow");
    const std::vector<std::uint8_t> edited = test::MaterialShaders::read("surface-glow-edited");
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
    EXPECT_THROW(static_cast<void>(assets.reload("shaders/glow.shader")), std::invalid_argument);
    EXPECT_EQ(shader.getVersion(), 2U);
    ASSERT_NO_THROW(fixture.frames(2));
    EXPECT_EQ(getLastMaterialBlock(), (std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.25F, 0.5F, 0.75F, 1.0F}));
}

// A surface shader with a coverage hook and a light hook declares their features in its variants, and the renderer asks for `coverage` in every pass and for `lighting` in its lit draws, so it draws lit with shadows and in the shadow maps with the variants it declares.
TEST_F(SurfaceShaders3DTest, DrawsASurfaceWithItsCoverageAndLightHooksInEveryPass) {
    fixture.package().setFile("content/shaders/hooked.shader", test::MaterialShaders::read("surface-hooked"));
    const graphics::Shader shader = fixture.engine().getAssets().load<graphics::Shader>("shader", "shaders/hooked.shader");
    const std::vector<std::string_view> features = shader.getFeatures();
    EXPECT_NE(std::ranges::find(features, "coverage"), features.end());
    EXPECT_NE(std::ranges::find(features, "lighting"), features.end());

    static_cast<void>(world->add({.mesh = makeQuad(), .materials = {Material3D::create({.shader = shader})}}));
    static_cast<void>(world->addLight({.direction = math::Vec3{0.3F, -1.0F, -0.2F}.getNormalized(), .castsShadows = true}));
    camera.position = {0.0F, 0.0F, 4.0F};
    renderWorldEachFrame();
    ASSERT_NO_THROW(fixture.frames(2));

    int draws = 0;
    for (const gpu::NullDevice::PassRecord& pass : getGpu().getLastFrame().passes) {
        draws += pass.draws;
    }

    EXPECT_GE(draws, 2) << "The surface draws in its view and in the shadow map of the sun.";
}

// A surface shader that writes the depth of the points it moves draws with the variants of `fragdepth` in every pass, and its draws take the rows of the matrix of the pass that give the w and the depth of a point and the eye of the pass: the camera of the view, and the direction of the sun along the parallel rays of its shadow map.
TEST_F(SurfaceShaders3DTest, GivesASurfaceThatWritesItsDepthTheDepthAndTheEyeOfEachPass) {
    fixture.package().setFile("content/shaders/moved.shader", test::MaterialShaders::read("surface-moved"));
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

    // The block starts with the settings, the eye, the depth numbers and the outline, then the row of the depth, the row of the w and the eye of the pass.
    // clang-format off
    const auto apply = [](const std::vector<float>& block, std::size_t row, math::Vec3 point) {
        return block[row] * point.x + block[row + 1] * point.y + block[row + 2] * point.z + block[row + 3];
    };
    // clang-format on
    bool seenFromCamera = false;
    bool seenFromSun = false;
    for (const std::vector<float>& block : getLastDrawBlocks()) {
        ASSERT_GE(block.size(), 28U);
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
