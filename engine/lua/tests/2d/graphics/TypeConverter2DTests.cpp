#include <gtest/gtest.h>

#include "haylen/2d/animation/Animation.hpp"
#include "haylen/2d/graphics/Camera.hpp"
#include "haylen/2d/graphics/ImageBlend.hpp"
#include "haylen/2d/graphics/NineSlice.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/SceneTransition.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "support/EnumNamesCheck.hpp"

namespace haylen::lua {

// Every value of the enums of 2D that cross the Lua boundary has a name that reads back as the same value.
TEST(TypeConverter2DTest, NamesEveryValueOfTheEnumsOf2D) {
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::graphics2d::Renderer2D::SortMode::Y));
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::graphics2d::ImageBlend::Pattern::Mask));
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::graphics2d::SceneTransition::Kind::Pixelate));
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::graphics2d::SceneTransition::Direction::DownRight));
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::graphics2d::Camera::Anchor::TopLeft));
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::graphics2d::NineSlice::Fill::Tile));
    EXPECT_TRUE(test::EnumNamesCheck::namesEveryValue(haylen::animation2d::Animation::Loop::PingPong));
}

} // namespace haylen::lua
