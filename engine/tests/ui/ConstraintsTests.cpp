#include <gtest/gtest.h>

#include "haylen/math/Vec2.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// An axis binds a node exactly, at most or not at all, and an axis without a maximum keeps any length a node asks for.
TEST(ConstraintsTest, BindsEachAxisByItsMode) {
    const Constraints open = Constraints::forWidth(Constraints::kUnbounded);
    EXPECT_EQ(open, Constraints::unbounded());
    EXPECT_FALSE(open.isWidthBounded());
    EXPECT_EQ(open.getAvailableWidth(), Constraints::kUnbounded);
    EXPECT_EQ(open.constrain({5000.0F, 20.0F}), (math::Vec2{5000.0F, 20.0F}));

    const Constraints narrow = Constraints::forWidth(200.0F);
    EXPECT_EQ(narrow.getWidthMode(), Constraints::Mode::AtMost);
    EXPECT_FALSE(narrow.isHeightBounded());
    EXPECT_EQ(narrow.constrain({300.0F, 50.0F}), (math::Vec2{200.0F, 50.0F}));
    EXPECT_EQ(narrow.constrain({120.0F, 50.0F}), (math::Vec2{120.0F, 50.0F}));

    const Constraints fixed = Constraints::exactly({120.0F, 40.0F});
    EXPECT_EQ(fixed.getHeightMode(), Constraints::Mode::Exactly);
    EXPECT_EQ(fixed.constrain({10.0F, 500.0F}), (math::Vec2{120.0F, 40.0F}));
}

// The room left once a margin or a padding takes its lengths keeps the modes of its axes and never goes below zero.
TEST(ConstraintsTest, DeflatesWithoutGoingBelowZero) {
    const Constraints room = Constraints::atMost({100.0F, 30.0F}).deflate(40.0F, 50.0F);
    EXPECT_EQ(room.getWidthMode(), Constraints::Mode::AtMost);
    EXPECT_EQ(room.getAvailableWidth(), 60.0F);
    EXPECT_EQ(room.getAvailableHeight(), 0.0F);

    const Constraints open = Constraints::unbounded().deflate(40.0F, 50.0F);
    EXPECT_FALSE(open.isWidthBounded());
    EXPECT_FALSE(open.isHeightBounded());
    EXPECT_EQ(open.getAvailableWidth(), Constraints::kUnbounded);

    EXPECT_EQ(Constraints::forWidth(-5.0F).getAvailableWidth(), 0.0F);
}

} // namespace haylen::ui
