#include <gtest/gtest.h>

#include <cmath>
#include <memory>
#include <stdexcept>
#include <vector>

#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/TerrainSurface3D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::terrain3d {

// The surface of a terrain: the array of the weights of its paint layers, which follows its changes, and the uniforms that place them and describe the layers.
class TerrainSurface3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        ASSERT_TRUE(fixture.readShaders3D());
        const graphics3d::Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
        graphics3d::Material3D::Options options;
        options.shader = shaders.getSurface("terrain");
        material = graphics3d::Material3D::create(options);
    }

    [[nodiscard]] static std::shared_ptr<Terrain3D> makeTerrain(int layers) {
        return std::make_shared<Terrain3D>(Terrain3D::Options{.resolution = 33, .size = 32.0F, .position = {-16.0F, 0.0F, -16.0F}, .chunkCells = 8, .layers = layers});
    }

    test::EngineFixture fixture;
    graphics3d::Material3D material;
};

// Each pixel holds the weights of four layers of its sample, the layers 1 to 4 in the first layer of the array and the layers 5 to 8 in the second.
TEST_F(TerrainSurface3DTest, WritesTheWeightsOfFourLayersIntoEachPixel) {
    const std::shared_ptr<Terrain3D> terrain = makeTerrain(6);
    terrain->applyBrush({.kind = Terrain3D::BrushKind::Paint, .center = {0.0F, 0.0F}, .radius = 40.0F, .strength = 1.0F, .falloff = 0.0F, .layer = 5});

    std::vector<std::uint8_t> pixels(33U * 33U * 4U);
    TerrainSurface3D::writeWeights(*terrain, 4, pixels);
    EXPECT_EQ(pixels[0], 0);
    EXPECT_EQ(pixels[1], Terrain3D::kFullWeight);
    EXPECT_EQ(pixels[2], 0);
    EXPECT_EQ(pixels[3], 0);

    std::vector<std::uint8_t> wrong(10);
    EXPECT_THROW(TerrainSurface3D::writeWeights(*terrain, 0, wrong), std::invalid_argument);
}

// The array covers the terrain from half a sample before its first sample, so the center of each pixel lies on its sample, and the layers reach the material in their order.
TEST_F(TerrainSurface3DTest, GivesTheMaterialTheAreaOfTheWeightsAndTheLookOfEachLayer) {
    const std::shared_ptr<Terrain3D> terrain = makeTerrain(2);
    TerrainSurface3D surface({.layers = {{.tile = 2.0F, .roughness = 0.5F}, {.tile = 8.0F, .metallic = 1.0F}}, .slopeStart = 0.5F, .slopeFinish = 1.0F, .stochasticCell = 3.0F});
    surface.update(fixture.engine().getGraphics(), terrain, material);

    const std::vector<float> area = material.get("terrain_area");
    EXPECT_FLOAT_EQ(area[0], -16.5F);
    EXPECT_FLOAT_EQ(area[1], -16.5F);
    EXPECT_FLOAT_EQ(area[2], 1.0F / 33.0F);

    const std::vector<float> settings = material.get("terrain_settings");
    EXPECT_FLOAT_EQ(settings[0], 2.0F);
    EXPECT_FLOAT_EQ(settings[2], std::cos(0.5F));
    EXPECT_FLOAT_EQ(settings[3], std::cos(1.0F));

    const std::vector<float> layers = material.get("terrain_layers");
    EXPECT_FLOAT_EQ(layers[0], 2.0F);
    EXPECT_FLOAT_EQ(layers[1], 0.5F);
    EXPECT_FLOAT_EQ(layers[4], 8.0F);
    EXPECT_FLOAT_EQ(layers[6], 1.0F);
    EXPECT_FLOAT_EQ(material.get("terrain_distance")[3], 3.0F);
    EXPECT_EQ(material.getTexture("terrain_weights"), surface.getWeights());
}

// A ground whose material holds no texture of normals gives its layers no strength of them, so the shader reads none, and takes the strength of each layer once the material holds one.
TEST_F(TerrainSurface3DTest, GivesTheLayersTheStrengthOfTheirNormalsOnlyWithATextureOfNormals) {
    graphics::Device& device = fixture.engine().getGraphics();
    const std::shared_ptr<Terrain3D> terrain = makeTerrain(2);
    TerrainSurface3D surface({.layers = {{.normalStrength = 0.5F}, {.normalStrength = 1.0F}}});
    surface.update(device, terrain, material);
    const std::vector<float> bare = material.get("terrain_layers");
    EXPECT_FLOAT_EQ(bare[3], 0.0F);
    EXPECT_FLOAT_EQ(bare[7], 0.0F);

    material.setTexture("terrain_normals", device.createTexture({.type = gpu::Device::TextureType::Array, .width = 4, .height = 4, .layers = 2}, math::Color{0.5F, 0.5F, 1.0F, 1.0F}));
    surface.update(device, terrain, material);
    const std::vector<float> dressed = material.get("terrain_layers");
    EXPECT_FLOAT_EQ(dressed[3], 0.5F);
    EXPECT_FLOAT_EQ(dressed[7], 1.0F);
}

// The array takes the weights again only where a brush painted, so an update of a terrain that stays the same or whose ground alone moved writes nothing, and the update of a small stroke writes the chunks that it touched.
TEST_F(TerrainSurface3DTest, WritesTheWeightsAgainOnlyWhereABrushPaints) {
    const std::shared_ptr<Terrain3D> terrain = makeTerrain(16);
    TerrainSurface3D surface({.layers = std::vector<TerrainSurface3D::Layer>(16)});
    graphics::Device& device = fixture.engine().getGraphics();
    surface.update(device, terrain, material);
    fixture.frames(1);

    {
        const test::AllocationTracker tracker;
        surface.update(device, terrain, material);
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 0);

    terrain->applyBrush({.kind = Terrain3D::BrushKind::Raise, .center = {0.0F, 0.0F}, .radius = 4.0F, .strength = 1.0F});
    surface.update(device, terrain, material);
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 0);

    terrain->applyBrush({.kind = Terrain3D::BrushKind::Paint, .center = {0.0F, 0.0F}, .radius = 4.0F, .strength = 1.0F, .layer = 1});
    surface.update(device, terrain, material);
    fixture.frames(1);
    EXPECT_EQ(fixture.device().getGpu().getLastFrame().imageWrites, 4);
}

TEST_F(TerrainSurface3DTest, RefusesATerrainWithLayersThatItDoesNotDescribeAndBadOptions) {
    TerrainSurface3D surface({});
    EXPECT_THROW(surface.update(fixture.engine().getGraphics(), makeTerrain(3), material), std::invalid_argument);
    EXPECT_THROW(TerrainSurface3D({.layers = {}}), std::invalid_argument);
    EXPECT_THROW(TerrainSurface3D({.layers = std::vector<TerrainSurface3D::Layer>(TerrainSurface3D::kMaxLayers + 1)}), std::invalid_argument);
    EXPECT_THROW(TerrainSurface3D({.slopeStart = 1.0F, .slopeFinish = 0.5F}), std::invalid_argument);

    graphics3d::Material3D standard = graphics3d::Material3D::create();
    EXPECT_THROW(surface.update(fixture.engine().getGraphics(), makeTerrain(1), standard), std::invalid_argument);
}

} // namespace haylen::terrain3d
