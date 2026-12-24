#include <gtest/gtest.h>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/StudioFixture.hpp"

namespace haylen::text {

class EffectsServiceTest : public ::testing::Test {
  protected:
    test::StudioFixture fixture;
};

// The effect of the plugin lifts its glyphs by the attribute of the tag, colors them red and hides all but the first, frame after frame without allocating, and the text shows plain glyphs once its owner ends.
TEST_F(EffectsServiceTest, RunsTheEffectOfAPluginInCOverTheGlyphsOfItsTagWhileItsOwnerLasts) {
    core::Engine& engine = fixture.engine();
    RichText text("a[lift height=6]bc[/lift]", {.family = engine.getService<FontLibrary>().getDefaultFamily(), .size = 20.0F}, engine.getService<TextPlugin>().getRegistry());
    const Layout& moved = text.getFrame();
    ASSERT_EQ(moved.glyphs.size(), 3U);
    EXPECT_FLOAT_EQ(moved.glyphs[1].baseline, moved.glyphs[0].baseline - 6.0F);
    EXPECT_EQ(moved.glyphs[0].color, math::Color::white());
    EXPECT_EQ(moved.glyphs[1].color, math::Color(1.0F, 0.0F, 0.0F, 1.0F));
    EXPECT_TRUE(moved.glyphs[1].visible);
    EXPECT_FALSE(moved.glyphs[2].visible);

    {
        const test::AllocationTracker allocations;
        text.update(1.0F / 60.0F);
        static_cast<void>(text.getFrame());
        EXPECT_EQ(allocations.getTotal(), 0U);
    }

    fixture.retire();
    const Layout& plain = text.getFrame();
    EXPECT_FLOAT_EQ(plain.glyphs[1].baseline, plain.glyphs[0].baseline);
    EXPECT_TRUE(plain.glyphs[2].visible);
}

} // namespace haylen::text
