#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class DerivedThemesTest : public ::testing::Test, public test::UiFixture {
  protected:
    void addTheme(const std::string& json, std::string_view base, core::Lifetime lifetime = {}) {
        const core::Json document = core::Json::parse(json);
        getUi().addTheme(getEngine(), core::JsonReader(document, "theme.json"), base, std::move(lifetime));
    }

    [[nodiscard]] math::Color getShown(Theme::Color role) {
        return getUi().getTheme().getColor(role);
    }

    static constexpr math::Color kRed = math::Color::fromHex(0xC80000FFU);
    static constexpr math::Color kGreen = math::Color::fromHex(0x00C800FFU);
};

// A person edits the theme that others start from, however many lie between, and each keeps what it changes itself.
TEST_F(DerivedThemesTest, FollowsTheBaseThroughEveryTheme) {
    addTheme(R"({"name": "brand", "colors": {"accent": "#FFC80000"}})", "dark");
    addTheme(R"({"name": "calm", "colors": {"text": "#FF00C800"}})", "brand");
    addTheme(R"({"name": "night", "metrics": {"controlRadius": 3}})", "calm");
    getUi().setTheme("night");
    ASSERT_EQ(getShown(Theme::Color::Accent), kRed);

    addTheme(R"({"name": "brand", "colors": {"accent": "#FF00C800"}})", "dark");
    EXPECT_EQ(getShown(Theme::Color::Accent), kGreen);
    EXPECT_EQ(getShown(Theme::Color::Text), kGreen);
    EXPECT_EQ(getUi().getTheme().getMetric(Theme::Metric::ControlRadius), 3.0F);
}

TEST_F(DerivedThemesTest, KeepsTheLookOnceTheBaseLeftAndFollowsTheNextOne) {
    auto plugin = std::make_unique<core::LifetimeSource>();
    addTheme(R"({"name": "brand", "colors": {"accent": "#FFC80000"}})", "dark", plugin->getLifetime());
    addTheme(R"({"name": "night", "metrics": {"controlRadius": 3}})", "brand");
    getUi().setTheme("night");

    plugin.reset();
    frames(2);
    EXPECT_EQ(getShown(Theme::Color::Accent), kRed);

    addTheme(R"({"name": "brand", "colors": {"accent": "#FF00C800"}})", "light");
    EXPECT_EQ(getShown(Theme::Color::Accent), kGreen);
    EXPECT_EQ(getShown(Theme::Color::Text), Theme::light().getColor(Theme::Color::Text));
}

// A theme may cover the one it starts from, as a plugin that changes the theme of the engine does, and never one that starts from it.
TEST_F(DerivedThemesTest, StartsFromTheThemeItCoversAndNeverFromItself) {
    addTheme(R"({"name": "dark", "colors": {"accent": "#FFC80000"}})", "dark");
    addTheme(R"({"name": "dark", "colors": {"text": "#FF00C800"}})", "dark");
    EXPECT_EQ(getShown(Theme::Color::Text), kGreen);
    EXPECT_EQ(getShown(Theme::Color::Accent), Theme::dark().getColor(Theme::Color::Accent));

    addTheme(R"({"name": "brand"})", "dark");
    addTheme(R"({"name": "night"})", "brand");
    try {
        addTheme(R"({"name": "brand"})", "night");
        FAIL() << "A theme started from one that starts from it.";
    } catch (const std::invalid_argument& failure) {
        EXPECT_EQ(std::string(failure.what()), R"(The theme "brand" cannot start from the theme "night", which starts from "brand" itself. Give one of them another base.)");
    }
}

} // namespace haylen::ui
