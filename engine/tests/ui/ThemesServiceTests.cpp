#include <gtest/gtest.h>

#include "haylen/core/Engine.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "support/StudioFixture.hpp"

namespace haylen::ui {

class ThemesServiceTest : public ::testing::Test {
  protected:
    [[nodiscard]] Ui& getUi() {
        return fixture.engine().getService<Ui>();
    }

    [[nodiscard]] math::Color getAccent() {
        return getUi().getTheme().getColor(Theme::Color::Accent);
    }

    test::StudioFixture fixture;
};

// The UI keeps the name that the app chose and draws the default theme in the place of the theme that left.
TEST_F(ThemesServiceTest, DrawsTheThemeOfAPluginInCWhileItsOwnerLasts) {
    getUi().setTheme("studio");
    EXPECT_EQ(getAccent(), math::Color::fromHex(0x102030FFU));
    EXPECT_EQ(getUi().getTheme().getColor(Theme::Color::Text), Theme::light().getColor(Theme::Color::Text));

    fixture.retire();
    fixture.frames(1);
    EXPECT_EQ(getUi().getThemeName(), "studio");
    EXPECT_EQ(getAccent(), Theme::dark().getColor(Theme::Color::Accent));
}

} // namespace haylen::ui
