#include <gtest/gtest.h>

#include <optional>

#include "haylen/debug/Picking.hpp"

namespace haylen::debug {

// Ranks the hits of things of 2D and 3D that one search offers.
class PickingTest : public ::testing::Test {
  protected:
    PickingTest() {
        picking.request({10.0F, 10.0F});
        picking.beginFrame();
    }

    [[nodiscard]] std::optional<Picking::Tag> take() {
        std::optional<Picking::Tag> hit;
        EXPECT_TRUE(picking.takeResult(hit));
        return hit;
    }

    static constexpr Picking::Placement kUnderThePoint{.outline = {math::Vec2{0.0F, 0.0F}, math::Vec2{20.0F, 0.0F}, math::Vec2{20.0F, 20.0F}, math::Vec2{0.0F, 20.0F}}};

    Picking picking;
};

// Of two hits of 3D of the same depth the nearer one wins, whatever the order they come in, and a thing of 3D that its drawer did not find under the point is no hit.
TEST_F(PickingTest, TakesTheNearestHitOf3D) {
    EXPECT_EQ(picking.getSearchPoint(), math::Vec2(10.0F, 10.0F));
    picking.offer({.owner = 1}, Picking::Placement3D{}, {}, 4.0F);
    picking.offer({.owner = 2}, Picking::Placement3D{}, {}, 2.0F);
    picking.offer({.owner = 3}, Picking::Placement3D{}, {}, 3.0F);
    picking.offer({.owner = 4}, Picking::Placement3D{}, {}, std::nullopt);
    EXPECT_EQ(take(), Picking::Tag{.owner = 2});
}

// A hit of 2D draws over a hit of 3D of the same depth, while a view of 3D of a higher order draws over both.
TEST_F(PickingTest, RanksHitsOf2DAndOf3DByTheirDepth) {
    picking.offer({.owner = 1}, kUnderThePoint, {});
    picking.offer({.owner = 2}, Picking::Placement3D{}, {}, 1.0F);
    EXPECT_EQ(take(), Picking::Tag{.owner = 1});

    picking.request({10.0F, 10.0F});
    picking.beginFrame();
    picking.offer({.owner = 1}, kUnderThePoint, {});
    picking.offer({.owner = 2}, Picking::Placement3D{}, {.canvasOrder = 1}, 1.0F);
    EXPECT_EQ(take(), Picking::Tag{.owner = 2});
}

// The selection of 3D takes the placement that its tag offers in each frame, and a frame that does not draw it leaves none.
TEST_F(PickingTest, FollowsTheSelectionOf3D) {
    picking.select({.owner = 5, .item = 7});
    picking.beginFrame();
    picking.offer({.owner = 5, .item = 7}, Picking::Placement3D{.transform = {.position = {1.0F, 2.0F, 3.0F}}, .form = Picking::Placement3D::Form::Parts}, {}, std::nullopt);
    ASSERT_TRUE(picking.getPlacement3D().has_value());
    EXPECT_EQ(picking.getPlacement3D()->transform.position, math::Vec3(1.0F, 2.0F, 3.0F));
    EXPECT_FALSE(picking.getPlacement().has_value());

    picking.beginFrame();
    EXPECT_FALSE(picking.getPlacement3D().has_value());
}

} // namespace haylen::debug
