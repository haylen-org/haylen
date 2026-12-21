#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "2d/graphics/GpuInstance.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SpriteBatch.hpp"
#include "haylen/2d/graphics/SpriteData.hpp"
#include "haylen/2d/graphics/SpriteLayout.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "support/AllocationTracker.hpp"
#include "support/DrawingScene.hpp"
#include "support/FrameRenderer.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

class SpriteData2DTest : public ::testing::Test {
  protected:
    [[nodiscard]] haylen::graphics::Texture makeTexture(int size = 8, haylen::graphics::Texture::Options options = {}) {
        return fixture.engine().getGraphics().createTexture(haylen::graphics::Image(size, size, haylen::math::Color::white()), options);
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    test::LuaFixture fixture;
};

// The record after a sprite of the batch program holds its four numbers and then the index of its texture.
TEST_F(SpriteData2DTest, PacksTheDataIntoTheRecordAfterTheSprite) {
    const haylen::graphics2d::GpuInstance packed = haylen::graphics2d::GpuInstance::makeData({.texture = 3, .values = {0.25F, -1.0F, 8.0F, 0.5F}});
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
    const std::vector<haylen::graphics::Texture> textures{makeTexture(8), makeTexture(16), makeTexture(32)};
    const std::vector<haylen::graphics2d::SpriteInstance> sprites(6, haylen::graphics2d::SpriteInstance{.size = {8.0F, 8.0F}});
    const std::vector<haylen::graphics2d::SpriteData> data{{.texture = 0}, {.texture = 1}, {.texture = 2}, {.texture = 1}, {.texture = 0}, {.texture = 2}};

    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginScreen();
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().drawBatch(textures, sprites, data);
    });
    // clang-format on
    EXPECT_EQ(stats.sprites, 6U);
    EXPECT_EQ(stats.instances, 12U);
    EXPECT_EQ(stats.drawCalls, 1U);

    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats sorted = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginWorld(haylen::graphics2d::Camera{}, {.sort = haylen::graphics2d::Renderer2D::SortMode::Y});
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().drawBatch(textures, sprites, data);
    });
    // clang-format on
    EXPECT_EQ(sorted.instances, 12U);
    EXPECT_EQ(sorted.drawCalls, 1U);

    // clang-format off
    const haylen::graphics2d::Renderer2D::Stats plain = test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginScreen();
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().drawBatch(std::span(textures).first(1), sprites, std::vector<haylen::graphics2d::SpriteData>(6, haylen::graphics2d::SpriteData{.values = {1.0F}}));
    });
    // clang-format on
    EXPECT_EQ(plain.instances, 6U);
    EXPECT_EQ(plain.drawCalls, 1U);

    // A drawn sprite of the batch names the texture it draws from.
    std::vector<std::string> labels;
    fixture.engine().getGraphics().setTextureLabel(textures[1], "middle.png");
    haylen::graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    renderer.beginScreen();
    renderer.drawBatch(textures, std::span(sprites).first(1), std::span(data).subspan(1, 1));
    renderer.visitDrawn([&labels](const haylen::graphics2d::Renderer2D::Drawn& drawn) { labels.emplace_back(drawn.label); });
    fixture.frames(1);
    EXPECT_EQ(labels, std::vector<std::string>{"middle.png"});
}

TEST_F(SpriteData2DTest, RejectsTexturesThatCannotShareABatch) {
    const haylen::graphics::Texture nearest = makeTexture();
    const haylen::graphics::Texture linear = makeTexture(8, {.filter = haylen::graphics::Texture::Filter::Linear});
    const std::vector<haylen::graphics2d::SpriteInstance> sprites(2);
    haylen::graphics2d::Renderer2D& renderer = fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
    renderer.beginScreen();

    EXPECT_THROW(renderer.drawBatch(std::vector<haylen::graphics::Texture>{nearest, linear}, sprites, {}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(std::vector<haylen::graphics::Texture>(9, nearest), sprites, {}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(std::vector<haylen::graphics::Texture>{}, sprites, {}), std::invalid_argument);
    const std::vector<haylen::graphics::Texture> pair{nearest, makeTexture()};
    EXPECT_THROW(renderer.drawBatch(pair, sprites, std::vector<haylen::graphics2d::SpriteData>{{.texture = 2}}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(pair, sprites, {}, {.partMask = nearest}), std::invalid_argument);
    renderer.beginWorld(haylen::graphics2d::Camera{}, {.ambientLight = haylen::math::Color::white()});
    EXPECT_THROW(renderer.drawBatch(pair, sprites, {}, {.normalMap = nearest}), std::invalid_argument);
    EXPECT_THROW(renderer.drawBatch(pair, sprites, {}, {.distortion = 1.0F}), std::invalid_argument);
    fixture.frames(1);
}

TEST_F(SpriteData2DTest, KeepsTheDataOfABatchWithItsSprites) {
    haylen::graphics2d::SpriteBatch batch(std::vector<haylen::graphics::Texture>{makeTexture(), makeTexture()});
    EXPECT_EQ(batch.getTextures().size(), 2U);
    batch.add({});
    batch.add({});
    EXPECT_EQ(batch.getData(1), haylen::graphics2d::SpriteData{});

    batch.setData(1, {.texture = 1, .values = {2.0F}});
    batch.add({});
    EXPECT_EQ(batch.getData(1).texture, 1U);
    EXPECT_EQ(batch.getData(2), haylen::graphics2d::SpriteData{});
    EXPECT_THROW(batch.setData(0, {.texture = 2}), std::invalid_argument);
    EXPECT_THROW(batch.setData(3, {}), std::out_of_range);

    batch.remove(0);
    EXPECT_EQ(batch.getData(0).values[0], 2.0F);
    batch.resize(4);
    EXPECT_EQ(batch.getData(3), haylen::graphics2d::SpriteData{});
    EXPECT_THROW((void)batch.bake(fixture.engine().getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer()), std::logic_error);

    // Fields of the data write every sprite, or none when a value names a texture the batch lacks, and read back with the texture counted from 1.
    const haylen::graphics2d::SpriteLayout layout(std::array{haylen::graphics2d::SpriteLayout::Field::Texture, haylen::graphics2d::SpriteLayout::Field::Data2});
    batch.writeFields(std::vector<float>{2.0F, 0.5F, 1.0F, 0.75F}, layout);
    EXPECT_EQ(batch.getData(0), (haylen::graphics2d::SpriteData{.texture = 1, .values = {2.0F, 0.5F}}));
    EXPECT_EQ(batch.getData(1), (haylen::graphics2d::SpriteData{.texture = 0, .values = {0.0F, 0.75F}}));
    EXPECT_THROW(batch.writeFields(std::vector<float>{1.0F, 0.0F, 3.0F, 0.0F}, layout), std::invalid_argument);
    EXPECT_EQ(batch.getData(0).texture, 1U);
    std::vector<float> read(4);
    batch.readFields(read, layout);
    EXPECT_EQ(read, (std::vector<float>{2.0F, 0.5F, 1.0F, 0.75F}));
}

// A frame that draws what the frame before it drew allocates nothing for a batch of several textures with data.
TEST_F(SpriteData2DTest, DrawsFramesWithoutAllocating) {
    haylen::graphics2d::SpriteBatch batch(std::vector<haylen::graphics::Texture>{makeTexture(8), makeTexture(16), makeTexture(32)});
    for (int index = 0; index < 300; ++index) {
        batch.add({.position = {static_cast<float>(index), 0.0F}, .size = {4.0F, 4.0F}});
        batch.setData(static_cast<std::size_t>(index), {.texture = static_cast<std::uint8_t>(index % 3), .values = {static_cast<float>(index)}});
    }

    // clang-format off
    fixture.engine().getService<haylen::core::SceneManager>().replace(std::make_shared<test::DrawingScene>([&batch](haylen::core::Engine& engine) {
        engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer().beginWorld(haylen::graphics2d::Camera{}, {.sort = haylen::graphics2d::Renderer2D::SortMode::Y});
        batch.draw(engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer());
    }));
    // clang-format on
    fixture.frames(5);
    const test::AllocationTracker tracker;
    fixture.frames(10);
    EXPECT_EQ(tracker.getTotal(), 0U);
}

TEST_F(SpriteData2DTest, DrawsBatchesOfSeveralTexturesFromLua) {
    lua("graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') small = graphics.newTexture(4, 4) large = graphics.newTexture(16, 16)");
    lua("crowd = graphics2d.newSpriteBatch({small, large}) crowd:add({x = 1}) crowd:add({x = 2, texture = 2, data = {0.5, 1}}) crowd:set(1, {data = {3}})");
    EXPECT_EQ(lua("local first, second = crowd:get(1), crowd:get(2) return first.texture .. ' ' .. first.data[1] .. ' ' .. first.width .. ' ' .. second.texture .. ' ' .. second.data[2] .. ' ' .. second.width"), "1 3.0 4.0 2 1.0 16.0");
    EXPECT_NE(lua("crowd:add({texture = 3})").find("A sprite draws from the texture 3 of its batch, which has 2 textures."), std::string::npos);
    EXPECT_NE(lua("crowd:add({data = {1, 2, 3, 4, 5}})").find("The data of a sprite holds up to 4 numbers, and this one has 5."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newSpriteBatch({small, graphics.newTexture(4, 4, {filter = 'linear'})})").find("The textures of a sprite batch share their filter, wrap and mipmaps"), std::string::npos);

    // clang-format off
    lua(R"(
        collections = require('haylen.collections')
        buffer = collections.newFloatBuffer(6)
        buffer:set(1, 10, 1, 0.5, 20, 2, 0.25)
        scene = require('haylen.scene')
        scene.push({render = function()
            graphics2d.beginScreen()
            crowd:draw()
            graphics2d.drawBatch({small, large}, {{x = 1}, {x = 2, texture = 2, data = {1}}})
            graphics2d.drawBatch({small, large}, buffer, {fields = {'x', 'texture', 'data1'}, width = 4, height = 4})
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(lua("local stats = graphics2d.stats() return stats.sprites .. ' ' .. stats.drawCalls"), "6 1");
    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::lua::graphics2d
