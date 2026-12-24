#include <gtest/gtest.h>

#include <memory>
#include <string>
#include <utility>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class ThemeFontsTest : public ::testing::Test, public test::UiFixture {
  protected:
    ThemeFontsTest() : UiFixture({{"content/fonts/serif.ttf", readFont("crimson-text-bold.ttf")}, {"content/fonts/plain.ttf", readFont("mplus-1p-regular.ttf")}}) {}

    [[nodiscard]] static std::string readFont(const std::string& name) {
        return test::TestFiles::readText(test::TestPaths::getData() / "fonts" / name);
    }

    // Adds the theme "story", whose body draws with the font "story" of a file.
    void addStory(const std::string& file, core::Lifetime lifetime = {}) {
        const core::Json document{{"name", "story"}, {"fontFiles", {{"story", file}}}, {"fonts", {{"body", {{"font", "story"}}}}}};
        getUi().addTheme(getEngine(), core::JsonReader(document, "theme.json"), "dark", std::move(lifetime));
    }

    [[nodiscard]] text::FontLibrary& getLibrary() {
        return getEngine().getService<text::FontLibrary>();
    }
};

// A person names another font file in the theme that shows, and the text lays out with it.
TEST_F(ThemeFontsTest, DrawsWithTheFileThatAnEditNames) {
    addStory("fonts/serif.ttf");
    getUi().setTheme("story");
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "line", "text": "Harbor lights", "align": "start"}]})");
    frames(2);
    const float serif = getBounds(*gui, "line").width;

    addStory("fonts/plain.ttf");
    frames(3);
    EXPECT_NE(getBounds(*gui, "line").width, serif);

    addStory("fonts/serif.ttf");
    frames(3);
    EXPECT_EQ(getBounds(*gui, "line").width, serif);
}

// A family that the app added keeps its name, and one that a theme brings leaves with the theme.
TEST_F(ThemeFontsTest, LeavesTheNamesOfTheAppAndTakesItsOwnAlong) {
    auto plugin = std::make_unique<core::LifetimeSource>();
    addStory("fonts/serif.ttf", plugin->getLifetime());
    EXPECT_NE(getLibrary().findFamily("story"), nullptr);
    plugin.reset();
    frames(3);
    EXPECT_EQ(getLibrary().findFamily("story"), nullptr);

    const core::LifetimeSource app;
    const auto family = std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = getEngine().getAssets().load<std::shared_ptr<text::Font>>("font", "fonts/plain.ttf")});
    getLibrary().addFamily("story", family, app.getLifetime());
    addStory("fonts/serif.ttf");
    EXPECT_EQ(getLibrary().findFamily("story"), family);
}

} // namespace haylen::ui
