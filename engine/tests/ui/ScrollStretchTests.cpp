#include <gtest/gtest.h>

#include "ui/ScrollStretch.hpp"
#include "ui/Scroller.hpp"

namespace haylen::ui {

class ScrollStretchTest : public ::testing::Test {
  protected:
    static constexpr float kStep = 1.0F / 60.0F;

    // Pulls the content of a scroller of the physics before its start.
    void pull(ScrollPhysics physics) {
        scroller.setPhysics(physics, physics, false, true);
        scroller.setRange(1000.0, 600.0);
        scroller.grab(-80.0, -80.0, kStep);
    }

    Scroller scroller;
};

TEST_F(ScrollStretchTest, ShowsStretchedContentAtTheEndItIsPulledFrom) {
    pull(ScrollPhysics::Stretch);
    ASSERT_LT(scroller.getOverscroll(), 0.0);
    EXPECT_DOUBLE_EQ(ScrollStretch::getShownOffset(scroller), 0.0);
}

TEST_F(ScrollStretchTest, ShowsBouncingContentPastTheEndItIsPulledFrom) {
    pull(ScrollPhysics::Bounce);
    ASSERT_LT(scroller.getOverscroll(), 0.0);
    EXPECT_DOUBLE_EQ(ScrollStretch::getShownOffset(scroller), scroller.getOffset());
}

} // namespace haylen::ui
