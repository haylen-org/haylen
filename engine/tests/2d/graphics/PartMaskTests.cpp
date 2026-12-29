#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>

#include "2d/graphics/GpuInstance2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/PartColors2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Image.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class PartMask2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] graphics::Texture makeTexture() {
        return fixture.engine().getGraphics().createTexture(graphics::Image(8, 8, math::Color::white()));
    }

    test::EngineFixture fixture;
};

// The record after a recolored sprite holds the colors of its red, green, blue and yellow parts in its first sixteen bytes.
TEST_F(PartMask2DTest, PacksThePartColorsIntoTheRecordAfterTheSprite) {
    const PartColors2D colors{.red = math::Color::fromHex(0xFFC03030U), .green = math::Color::fromHex(0xFF30C030U), .blue = math::Color::fromHex(0x803030C0U), .yellow = math::Color::transparent()};
    const GpuInstance2D packed = GpuInstance2D::makeParts(colors);
    std::array<std::uint32_t, 4> read{};
    std::memcpy(read.data(), &packed, sizeof(read));
    EXPECT_EQ(read[0], colors.red.toRgba8());
    EXPECT_EQ(read[1], colors.green.toRgba8());
    EXPECT_EQ(read[2], colors.blue.toRgba8());
    EXPECT_EQ(read[3], 0U);
}

// Recolored sprites take two records each and still share one draw call when they share their texture and mask, while sprites without a mask draw apart.
TEST_F(PartMask2DTest, DrawsRecoloredSpritesAndBatchesInOneCall) {
    const graphics::Texture texture = makeTexture();
    const graphics::Texture mask = makeTexture();
    const std::vector<SpriteInstance2D> sprites(5, SpriteInstance2D{.size = {8.0F, 8.0F}});
    const std::vector<PartColors2D> colors{PartColors2D{.red = math::Color::black()}};

    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.draw({.texture = texture, .partColors = {.green = math::Color::black()}, .order = {.partMask = mask}});
        renderer.drawBatch(texture, sprites, {.order = {.partMask = mask}, .partColors = colors});
        renderer.draw({.texture = texture});
    });
    // clang-format on

    EXPECT_EQ(stats.sprites, 7U);
    EXPECT_EQ(stats.instances, 13U);
    EXPECT_EQ(stats.drawCalls, 2U);

    // A canvas that sorts by y sorts every recolored sprite of a batch on its own.
    // clang-format off
    const Renderer2D::Stats sorted = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        Camera2D camera;
        engine.getService<Renderer2D>().beginWorld(camera, {.sort = Renderer2D::SortMode::Y});
        engine.getService<Renderer2D>().drawBatch(texture, sprites, {.order = {.partMask = mask}});
    });
    // clang-format on
    EXPECT_EQ(sorted.sprites, 5U);
    EXPECT_EQ(sorted.instances, 10U);
    EXPECT_EQ(sorted.drawCalls, 1U);
}

TEST_F(PartMask2DTest, RejectsMaterialsBakedBatchesAndTheirOwnTarget) {
    const graphics::Texture texture = makeTexture();
    const graphics::RenderTarget target = fixture.engine().getGraphics().createRenderTarget(16, 16);
    Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    const std::vector<SpriteInstance2D> sprites(2);
    const StaticSpriteBatch2D baked = renderer.createStaticBatch(texture, sprites);

    renderer.beginScreen();
    EXPECT_THROW(renderer.drawStatic(baked, {.order = {.partMask = texture}}), std::invalid_argument);
    Camera2D camera;
    renderer.beginTarget(target, camera);
    EXPECT_THROW(renderer.draw({.texture = texture, .order = {.partMask = target.getTexture()}}), std::invalid_argument);
    fixture.frames(1);
}

TEST_F(PartMask2DTest, KeepsThePartColorsOfABatchWithItsSprites) {
    SpriteBatch2D batch(makeTexture());
    batch.add({});
    batch.add({});
    EXPECT_EQ(batch.getPartColors(1), PartColors2D{});

    batch.setPartColors(1, {.blue = math::Color::black()});
    batch.add({});
    EXPECT_EQ(batch.getPartColors(1).blue, math::Color::black());
    EXPECT_EQ(batch.getPartColors(2), PartColors2D{});

    batch.remove(0);
    EXPECT_EQ(batch.getPartColors(0).blue, math::Color::black());
    batch.resize(4);
    EXPECT_EQ(batch.getPartColors(3), PartColors2D{});
    EXPECT_THROW(batch.setPartColors(4, {}), std::out_of_range);
    EXPECT_THROW(static_cast<void>(batch.getPartColors(4)), std::out_of_range);
    batch.clear();
    batch.add({});
    EXPECT_EQ(batch.getPartColors(0), PartColors2D{});
}

} // namespace haylen::graphics2d
