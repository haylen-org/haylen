#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/LayerTexture3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Packs the maps of the layers of a material into one texture array, stretching the smaller maps to the largest size.
class LayerTexture3DTest : public ::testing::Test {};

// A layer of the size of the texture keeps its bytes, and a smaller one blends the pixels around each pixel center of the layer.
TEST_F(LayerTexture3DTest, StretchesTheSmallerMapsToTheLargestSize) {
    const graphics::Image wide(4, 1, std::vector<std::uint8_t>(16, 200));
    const graphics::Image ramp(2, 2, std::vector<std::uint8_t>{0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 0, 0, 255, 255, 255, 255});
    const std::array<const graphics::Image*, 2> images{&wide, &ramp};
    const LayerTexture3D::Layers layers = LayerTexture3D::pack(images);

    ASSERT_EQ(layers.width, 4);
    ASSERT_EQ(layers.height, 2);
    ASSERT_EQ(layers.count, 2);
    ASSERT_EQ(layers.pixels.size(), 64U);
    EXPECT_TRUE(std::ranges::all_of(std::span(layers.pixels).first(32), [](std::uint8_t value) { return value == 200; }));

    const std::array<std::uint8_t, 4> stretched{layers.pixels[32], layers.pixels[36], layers.pixels[40], layers.pixels[44]};
    EXPECT_EQ(stretched, (std::array<std::uint8_t, 4>{0, 64, 191, 255}));
}

TEST_F(LayerTexture3DTest, MakesATextureArrayOfValues) {
    test::EngineFixture fixture;
    const graphics::Image first(8, 8);
    const graphics::Image second(4, 16);
    const std::array<const graphics::Image*, 2> images{&first, &second};
    const graphics::Texture texture = LayerTexture3D::create(fixture.engine().getGraphics(), images);

    EXPECT_EQ(texture.getType(), gpu::Device::TextureType::Array);
    EXPECT_EQ(texture.getLayers(), 2);
    EXPECT_EQ(texture.getWidth(), 8);
    EXPECT_EQ(texture.getHeight(), 16);
    EXPECT_EQ(texture.getColorSpace(), graphics::Texture::ColorSpace::Linear);
    EXPECT_GT(texture.getMipLevels(), 1);
    EXPECT_THROW(static_cast<void>(LayerTexture3D::pack({})), std::invalid_argument);
}

} // namespace haylen::graphics3d
