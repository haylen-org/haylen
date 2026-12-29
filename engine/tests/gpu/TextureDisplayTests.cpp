#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/Renderer3DFixture.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureDisplay.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::gpu {

// Draws the pictures of textures that the texture window shows on the device of each graphics API and reads them back.
class GpuTextureDisplayTest : public test::Renderer3DFixture {
  protected:
    [[nodiscard]] graphics::Image readPicture(const graphics::Texture& texture, int side, const graphics::TextureDisplay& display) {
        core::Engine& engine = fixture->engine();
        const graphics::RenderTarget picture = engine.getGraphics().createRenderTarget(side, side);
        engine.getGraphics().displayTexture(engine.getFrameComposer(), texture, display, picture);
        fixture->frames(1);
        return readTarget(picture);
    }
};

// A picture larger than its texture repeats each texel over the pixels it covers, with the colors and the alpha of the texel, or with one channel as gray between the values that show black and white.
TEST_P(GpuTextureDisplayTest, ShowsTheTexelsWithTheirChannelsAndRange) {
    constexpr std::array<std::uint8_t, 16> kTexels{255, 128, 0, 255, 0, 64, 255, 128, 10, 191, 30, 255, 40, 160, 60, 255};
    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(kTexels))};
    const graphics::Texture texture = fixture->engine().getGraphics().createTexture(graphics::Device::TextureData{.width = 2, .height = 2, .levels = levels}, {.filter = graphics::Texture::Filter::Nearest});

    const graphics::Image colors = readPicture(texture, 8, {});
    const graphics::Image green = readPicture(texture, 8, {.channels = graphics::TextureDisplay::Channels::Green, .low = 0.25F, .high = 0.75F});
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            const std::size_t texel = static_cast<std::size_t>(y / 4 * 2 + x / 4) * 4;
            EXPECT_TRUE(test::GpuFixture::isNear(colors.getPixel(x, y), math::Color::fromRgba8(kTexels[texel], kTexels[texel + 1], kTexels[texel + 2], kTexels[texel + 3]))) << x << ", " << y;

            const float gray = std::clamp((static_cast<float>(kTexels[texel + 1]) / 255.0F - 0.25F) / 0.5F, 0.0F, 1.0F);
            EXPECT_TRUE(test::GpuFixture::isNear(green.getPixel(x, y), {gray, gray, gray, 1.0F})) << x << ", " << y;
        }
    }
}

// The depths of the shadow map of a spot light show the surface that casts the shadow in front of the empty map around it, on every device that draws shadows. The near plane of the light stands at a thousandth of its range, so the surface at 4 of its 10 meters lies 0.0015 from the depth of the empty map, and a range of 0.003 from that depth shows it as the middle gray. Only the tile of the light is cleared, so the rest of the map holds anything.
TEST_P(GpuTextureDisplayTest, ShowsTheDepthsOfAShadowMap) {
    if (!castsShadows()) {
        GTEST_SKIP() << kNoShadows;
    }

    static_cast<void>(world->add({.mesh = makeQuad(2.0F), .materials = {graphics3d::Material3D::create({})}, .transform = placedAt({})}));
    static_cast<void>(world->addLight({.type = lighting3d::Light3D::Type::Spot, .intensity = 40.0F, .position = {0.0F, 0.0F, 4.0F}, .direction = {0.0F, 0.0F, -1.0F}, .range = 10.0F, .outerConeAngle = 0.8F, .castsShadows = true}));
    drawFrames(3);

    std::vector<graphics::Texture> living;
    fixture->engine().getGraphics().readTextures(living);
    const auto atlas = std::ranges::find(living, std::string_view("3D shadow maps"), &graphics::Texture::getLabel);
    ASSERT_NE(atlas, living.end());

    const bool reversed = fixture->engine().getService<graphics3d::Renderer3D>().getDepthConvention().reversedDepth;
    const graphics::TextureDisplay display = reversed ? graphics::TextureDisplay{.low = 0.0F, .high = 0.003F} : graphics::TextureDisplay{.low = 0.997F, .high = 1.0F};
    const graphics::Image picture = readPicture(*atlas, 1024, display);
    const float empty = reversed ? 0.0F : 1.0F;
    int emptyPixels = 0;
    int surfacePixels = 0;
    for (int y = 0; y < picture.getHeight(); ++y) {
        for (int x = 0; x < picture.getWidth(); ++x) {
            const math::Color color = picture.getPixel(x, y);
            EXPECT_EQ(color.r, color.g);
            emptyPixels += std::abs(color.r - empty) < 0.02F ? 1 : 0;
            surfacePixels += std::abs(color.r - 0.5F) < 0.02F ? 1 : 0;
        }
    }
    EXPECT_GT(emptyPixels, 0);
    EXPECT_GT(surfacePixels, 0);
}

INSTANTIATE_TEST_SUITE_P(Devices, GpuTextureDisplayTest, ::testing::ValuesIn(test::GpuFixture::getTestedApis()), test::GpuFixture::nameApi);

} // namespace haylen::gpu
