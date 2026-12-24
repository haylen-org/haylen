#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <vector>

#include "haylen/2d/graphics/SpriteBatch2D.hpp"
#include "haylen/2d/graphics/SpriteLayout2D.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics2d {

TEST(SpriteLayout2DTest, MovesSpriteFieldsThroughFloats) {
    const SpriteLayout2D layout(std::array{SpriteLayout2D::Field::X, SpriteLayout2D::Field::Y, SpriteLayout2D::Field::Rotation, SpriteLayout2D::Field::Alpha}, {.size = {4.0F, 4.0F}});
    EXPECT_EQ(layout.getStride(), 4U);
    const std::vector<float> values{1.0F, 2.0F, 0.5F, 0.25F, 3.0F, 4.0F, 1.0F, 1.0F, 9.0F};
    EXPECT_EQ(layout.getCount(values), 2U);
    const SpriteInstance2D second = layout.makeSprite(values, 1);
    EXPECT_EQ(second.position, math::Vec2(3.0F, 4.0F));
    EXPECT_EQ(second.rotation, 1.0F);
    EXPECT_EQ(second.size, math::Vec2(4.0F, 4.0F));

    std::vector<float> stored(4);
    layout.store(layout.makeSprite(values, 0), {}, stored, 0);
    EXPECT_EQ(stored, (std::vector<float>{1.0F, 2.0F, 0.5F, 0.25F}));
    EXPECT_THROW(SpriteLayout2D({}), std::invalid_argument);
    EXPECT_THROW(SpriteLayout2D(std::array{SpriteLayout2D::Field::X, SpriteLayout2D::Field::Y, SpriteLayout2D::Field::X}), std::invalid_argument);
    EXPECT_EQ(core::EnumNames<SpriteLayout2D::Field>::fromName("sourceWidth"), SpriteLayout2D::Field::SourceWidth);
    EXPECT_EQ(core::EnumNames<SpriteLayout2D::Field>::name(SpriteLayout2D::Field::PivotY), "pivotY");
    EXPECT_FALSE(core::EnumNames<SpriteLayout2D::Field>::fromName("depth").has_value());
}

// Every field a layout names reads and writes the value of the sprite or of its data that it stands for, where the texture counts from 1.
TEST(SpriteLayout2DTest, StoresAndAppliesEveryField) {
    std::vector<SpriteLayout2D::Field> fields;
    std::vector<float> values;
    for (int field = 0; field <= static_cast<int>(SpriteLayout2D::Field::Data4); ++field) {
        fields.push_back(static_cast<SpriteLayout2D::Field>(field));
        values.push_back(static_cast<float>(field + 1) * 0.5F);
    }

    values[static_cast<std::size_t>(SpriteLayout2D::Field::Texture)] = 9.0F;
    const SpriteLayout2D layout(fields);
    const SpriteInstance2D sprite = layout.makeSprite(values, 0);
    EXPECT_EQ(sprite.position, math::Vec2(0.5F, 1.0F));
    EXPECT_EQ(sprite.size, math::Vec2(1.5F, 2.0F));
    EXPECT_EQ(sprite.rotation, 2.5F);
    EXPECT_EQ(sprite.tilt, 3.0F);
    EXPECT_EQ(sprite.pivot, math::Vec2(3.5F, 4.0F));
    EXPECT_EQ(sprite.color, (math::Color{4.5F, 5.0F, 5.5F, 6.0F}));
    EXPECT_EQ(sprite.source, (math::Rect2D{6.5F, 7.0F, 7.5F, 8.0F}));
    const SpriteData2D data = layout.makeData(values, 0);
    EXPECT_EQ(data, (SpriteData2D{.texture = 8, .values = {9.0F, 9.5F, 10.0F, 10.5F}}));
    EXPECT_TRUE(layout.hasData());
    EXPECT_FALSE(SpriteLayout2D(std::array{SpriteLayout2D::Field::X}).hasData());
    EXPECT_TRUE(SpriteLayout2D(std::array{SpriteLayout2D::Field::X}, {}, {.texture = 1}).hasData());

    std::vector<float> stored(values.size());
    layout.store(sprite, data, stored, 0);
    EXPECT_EQ(stored, values);
}

TEST(SpriteLayout2DTest, UpdatesBatchesInBulk) {
    test::EngineFixture fixture;
    SpriteBatch2D batch(fixture.engine().getGraphics().getWhiteTexture());
    batch.resize(3, {.size = {2.0F, 2.0F}});
    const SpriteLayout2D layout(std::array{SpriteLayout2D::Field::X, SpriteLayout2D::Field::Y});
    const std::vector<float> values{1.0F, 2.0F, 3.0F, 4.0F};
    batch.writeFields(values, layout, 1);
    EXPECT_EQ(batch.get(1).position, math::Vec2(1.0F, 2.0F));
    EXPECT_EQ(batch.get(2).position, math::Vec2(3.0F, 4.0F));
    EXPECT_EQ(batch.get(2).size, math::Vec2(2.0F, 2.0F));

    std::vector<float> read(6);
    batch.readFields(read, layout);
    EXPECT_EQ(read, (std::vector<float>{0.0F, 0.0F, 1.0F, 2.0F, 3.0F, 4.0F}));
    EXPECT_THROW(batch.writeFields(values, layout, 4), std::out_of_range);
    EXPECT_THROW(batch.readFields(read, layout, 4), std::out_of_range);
}

} // namespace haylen::graphics2d
