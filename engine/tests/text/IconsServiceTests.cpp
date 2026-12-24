#include <gtest/gtest.h>

#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "support/StudioFixture.hpp"

namespace haylen::text {

class IconsServiceTest : public ::testing::Test {
  protected:
    test::StudioFixture fixture;
};

// The icon is as tall as the text and as wide as the shape of the region that the plugin names, which is half of its image.
TEST_F(IconsServiceTest, ShowsTheIconOfAPluginInCWhileItsOwnerLasts) {
    core::Engine& engine = fixture.engine();
    RichText text("[icon=studio-badge]", {.family = engine.getService<FontLibrary>().getDefaultFamily(), .size = 20.0F}, engine.getService<TextPlugin>().getRegistry());
    ASSERT_EQ(text.getLayout().images.size(), 1U);
    EXPECT_EQ(text.getLayout().images[0].rect.getSize(), math::Vec2(40.0F, 20.0F));

    fixture.retire();
    EXPECT_THROW(static_cast<void>(text.getLayout()), std::invalid_argument);
}

} // namespace haylen::text
