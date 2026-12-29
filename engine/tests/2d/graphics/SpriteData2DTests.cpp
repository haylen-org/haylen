#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/graphics/GpuInstance2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/2d/graphics/SpriteData2D.hpp"
#include "haylen/2d/graphics/SpriteLayout2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Image.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

class SpriteData2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] graphics::Texture makeTexture(int size = 8, graphics::Texture::Options options = {}) {
        return fixture.engine().getGraphics().createTexture(graphics::Image(size, size, math::Color::white()), options);
    }

    test::EngineFixture fixture;
};

// The record after a sprite of the batch program holds its four numbers and then the index of its texture.
TEST_F(SpriteData2DTest, PacksTheDataIntoTheRecordAfterTheSprite) {
    const GpuInstance2D packed = GpuInstance2D::makeData({.texture = 3, .values = {0.25F, -1.0F, 8.0F, 0.5F}});
    std::array<float, 5> read{};
    std::memcpy(read.data(), &packed, sizeof(read));
    EXPECT_EQ(read[0], 0.25F);
    EXPECT_EQ(read[1], -1.0F);
    EXPECT_EQ(read[2], 8.0F);
    EXPECT_EQ(read[3], 0.5F);
    EXPECT_EQ(read[4], 3.0F);
    EXPECT_EQ(packed.getDataTexture(), 3U);
}

// Sprites of three textures share one draw call with two records each, sorted by y or not, while data without a material or several textures keeps one record per sprite.
TEST_F(SpriteData2DTest, DrawsTheSpritesOfSeveralTexturesInOneCall) {
    const std::vector<graphics::Texture> textures{makeTexture(8), makeTexture(16), makeTexture(32)};
    const std::vector<SpriteInstance2D> sprites(6, SpriteInstance2D{.size = {8.0F, 8.0F}});
    const std::vector<SpriteData2D> data{{.texture = 0}, {.texture = 1}, {.texture = 2}, {.texture = 1}, {.texture = 0}, {.texture = 2}};

    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        engine.getService<Renderer2D>().beginScreen();
        engine.getService<Renderer2D>().drawBatch(textures, sprites, data);
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 6U);
    EXPECT_EQ(stats.instances, 12U);
    EXPECT_EQ(stats.drawCalls, 1U);

    // clang-format off
    const Renderer2D::Stats sorted = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        engine.getService<Renderer2D>().beginWorld(Camera2D{}, {.sort = Renderer2D::SortMode::Y});
        engine.getService<Renderer2D>().drawBatch(textures, sprites, data);
    });
    // clang-format on
    EXPECT_EQ(sorted.instances, 12U);
    EXPECT_EQ(sorted.drawCalls, 1U);

    // clang-format off
    const Renderer2D::Stats plain = test::FrameRenderer::renderOnce(fixture, [&](core::Engine& engine) {
        engine.getService<Renderer2D>().beginScreen();
        engine.getService<Renderer2D>().drawBatch(std::span(textures).first(1), sprites, std::vector<SpriteData2D>(6, SpriteData2D{.values = {1.0F}}));
    });
    // clang-format on
    EXPECT_EQ(plain.instances, 6U);
    EXPECT_EQ(plain.drawCalls, 1U);

    // A drawn sprite of the batch names the texture it draws from.
    std::vector<std::string> labels;
    fixture.engine().getGraphics().setTextureLabel(textures[1], "middle.png");
    Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    renderer.beginScreen();
    renderer.drawBatch(textures, std::span(sprites).first(1), std::span(data).subspan(1, 1));
    renderer.visitDrawn([&labels](const Renderer2D::Drawn& drawn) { labels.emplace_back(drawn.label); });
    fixture.frames(1);
    EXPECT_EQ(labels, std::vector<std::string>{"middle.png"});
}

TEST_F(SpriteData2DTest, RejectsTexturesThatCannotShareABatch) {
    const graphics::Texture nearest = makeTexture(8, {.filter = graphics::Texture::Filter::Nearest});
    const graphics::Texture linear = makeTexture(8, {.filter = graphics::Texture::Filter::Linear});
    const std::vector<SpriteInstance2D> sprites(2);
    Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    renderer.beginScreen();

    EXPECT_THROW(renderer.drawBatch(std::vector<graphics::Texture>{nearest, linear}, sprites, {}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(std::vector<graphics::Texture>(9, nearest), sprites, {}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(std::vector<graphics::Texture>{}, sprites, {}), std::invalid_argument);
    const std::vector<graphics::Texture> pair{nearest, makeTexture(8, {.filter = graphics::Texture::Filter::Nearest})};
    EXPECT_THROW(renderer.drawBatch(pair, sprites, std::vector<SpriteData2D>{{.texture = 2}}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(pair, sprites, {}, {.order = {.partMask = nearest}}), std::invalid_argument);
    renderer.beginWorld(Camera2D{}, {.ambientLight = math::Color::white()});
    EXPECT_THROW(renderer.drawBatch(pair, sprites, {}, {.order = {.normalMap = nearest}}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(pair, sprites, {}, {.order = {.distortion = 1.0F}}), std::invalid_argument);
    fixture.frames(1);
}

TEST_F(SpriteData2DTest, KeepsTheDataOfABatchWithItsSprites) {
    SpriteBatch2D batch(std::vector<graphics::Texture>{makeTexture(), makeTexture()});
    EXPECT_EQ(batch.getTextures().size(), 2U);
    batch.add({});
    batch.add({});
    EXPECT_EQ(batch.getData(1), SpriteData2D{});

    batch.setData(1, {.texture = 1, .values = {2.0F}});
    batch.add({});
    EXPECT_EQ(batch.getData(1).texture, 1U);
    EXPECT_EQ(batch.getData(2), SpriteData2D{});
    EXPECT_THROW(batch.setData(0, {.texture = 2}), std::invalid_argument);
    EXPECT_THROW(batch.setData(3, {}), std::out_of_range);

    batch.remove(0);
    EXPECT_EQ(batch.getData(0).values[0], 2.0F);
    batch.resize(4);
    EXPECT_EQ(batch.getData(3), SpriteData2D{});
    EXPECT_THROW(static_cast<void>(batch.bake(fixture.engine().getService<Renderer2D>())), std::logic_error);

    // Fields of the data write every sprite, or none when a value names a texture the batch lacks, and read back with the texture counted from 1.
    const SpriteLayout2D layout(std::array{SpriteLayout2D::Field::Texture, SpriteLayout2D::Field::Data2});
    batch.writeFields(std::vector<float>{2.0F, 0.5F, 1.0F, 0.75F}, layout);
    EXPECT_EQ(batch.getData(0), (SpriteData2D{.texture = 1, .values = {2.0F, 0.5F}}));
    EXPECT_EQ(batch.getData(1), (SpriteData2D{.texture = 0, .values = {0.0F, 0.75F}}));
    EXPECT_THROW(batch.writeFields(std::vector<float>{1.0F, 0.0F, 3.0F, 0.0F}, layout), std::invalid_argument);
    EXPECT_EQ(batch.getData(0).texture, 1U);
    std::vector<float> read(4);
    batch.readFields(read, layout);
    EXPECT_EQ(read, (std::vector<float>{2.0F, 0.5F, 1.0F, 0.75F}));
}

// A frame that draws what the frame before it drew allocates nothing for a batch of several textures with data.
TEST_F(SpriteData2DTest, DrawsFramesWithoutAllocating) {
    SpriteBatch2D batch(std::vector<graphics::Texture>{makeTexture(8), makeTexture(16), makeTexture(32)});
    for (int index = 0; index < 300; ++index) {
        batch.add({.position = {static_cast<float>(index), 0.0F}, .size = {4.0F, 4.0F}});
        batch.setData(static_cast<std::size_t>(index), {.texture = static_cast<std::uint8_t>(index % 3), .values = {static_cast<float>(index)}});
    }

    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&batch](core::Engine& engine) {
        engine.getService<Renderer2D>().beginWorld(Camera2D{}, {.sort = Renderer2D::SortMode::Y});
        batch.draw(engine.getService<Renderer2D>());
    }));
    // clang-format on
    fixture.frames(5);
    const test::AllocationTracker tracker;
    fixture.frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::graphics2d
