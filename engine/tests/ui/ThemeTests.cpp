#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::ui {

class ThemeTest : public ::testing::Test {
  protected:
    // Hands every theme image the same texture and remembers what was asked for.
    struct Loader {
        graphics::Texture texture;
        std::vector<std::string> paths;
        std::vector<graphics::Texture::Options> options;

        Theme::TextureLoader function() {
            // clang-format off
            return [this](std::string_view path, graphics::Texture::Options requested) {
                paths.emplace_back(path);
                options.push_back(requested);
                return texture;
            };
            // clang-format on
        }
    };
};

// Toasts and tooltips carry text over whatever lies under them, so nothing under them shows through their surfaces.
TEST_F(ThemeTest, PaintsTheSurfacesUnderTextOpaque) {
    for (const Theme& theme : {Theme::dark(), Theme::light(), Theme::darkHighContrast(), Theme::lightHighContrast()}) {
        for (const Theme::Color role : {Theme::Color::Window, Theme::Color::Panel, Theme::Color::Raised, Theme::Color::Tooltip}) {
            EXPECT_EQ(theme.getColor(role).a, 1.0F) << theme.getName() << " " << static_cast<int>(role);
        }
    }
}

TEST_F(ThemeTest, ReadsThemesOnTopOfABase) {
    test::EngineFixture fixture;
    Loader loader{.texture = fixture.engine().getGraphics().createTexture(graphics::Image(64, 32, math::Color::white())), .paths = {}, .options = {}};

    // clang-format off
    const core::Json document = core::Json::parse(R"({
        "name": "wood",
        "imageFilter": "linear",
        "colors": {"accent": "#FF8B5A2B", "text": "#1B1E2B"},
        "metrics": {"controlHeight": 80, "panelPadding": 36},
        "fonts": {"title": {"font": "pixel", "size": 72}, "body": {"size": 34}},
        "fontFiles": {"pixel": "fonts/pixel.ttf"},
        "surfaces": {
            "panel": {"image": "ui/panel.png", "slice": [8, 12], "scale": 2, "padding": [4, 6, 8, 10], "tint": "#80FFFFFF", "filter": "linear", "fill": "tile"},
            "button": {"image": "ui/button.png", "source": [0, 0, 32, 32], "slice": 6},
            "trackFill": {"image": "ui/fill.png", "slice": [0, 4], "colorize": true},
            "badge": {"image": "ui/badge.png", "pieces": [[0,0,4,4],[4,0,4,4],[8,0,4,4],[0,4,4,4],[4,4,4,4],[8,4,4,4],[0,8,4,4],[4,8,4,4],[8,8,4,4]]},
            "card": null
        }
    })");
    // clang-format on
    const Theme theme = Theme::fromJson(core::JsonReader(document, "themes/wood.json"), Theme::light(), loader.function());

    EXPECT_EQ(theme.getName(), "wood");
    EXPECT_EQ(theme.getImageFilter(), graphics::Texture::Filter::Linear);
    const std::optional<math::Color> accent = math::Color::parse("#FF8B5A2B");
    const std::optional<math::Color> text = math::Color::parse("#1B1E2B");
    ASSERT_TRUE(accent.has_value());
    ASSERT_TRUE(text.has_value());
    EXPECT_EQ(theme.getColor(Theme::Color::Accent), *accent);
    EXPECT_EQ(theme.getColor(Theme::Color::Text), *text);
    EXPECT_EQ(theme.getColor(Theme::Color::Window), Theme::light().getColor(Theme::Color::Window));
    EXPECT_EQ(theme.getMetric(Theme::Metric::ControlHeight), 80.0F);
    EXPECT_EQ(theme.getFont(Theme::Font::Title).font, "pixel");
    EXPECT_EQ(theme.getFont(Theme::Font::Title).size, 72.0F);
    EXPECT_EQ(theme.getFont(Theme::Font::Body).font, "default");
    EXPECT_EQ(theme.getFont(Theme::Font::Body).size, 34.0F);
    EXPECT_EQ(theme.getFontFiles().at("pixel"), "fonts/pixel.ttf");

    const Theme::Image* panel = theme.getSurface(Theme::Surface::Panel);
    ASSERT_NE(panel, nullptr);
    EXPECT_EQ(panel->scale, 2.0F);
    EXPECT_EQ(panel->padding, (math::Insets{.left = 10.0F, .top = 4.0F, .right = 6.0F, .bottom = 8.0F}));
    EXPECT_EQ(panel->slice.getBorders(), (math::Insets{.left = 12.0F, .top = 8.0F, .right = 12.0F, .bottom = 8.0F}));
    EXPECT_EQ(panel->slice.fill, graphics2d::NineSlice2D::Fill::Tile);
    EXPECT_FLOAT_EQ(panel->tint.a, 128.0F / 255.0F);
    EXPECT_FALSE(panel->colorize);
    const Theme::Image* fill = theme.getSurface(Theme::Surface::TrackFill);
    const Theme::Image* button = theme.getSurface(Theme::Surface::Button);
    const Theme::Image* badge = theme.getSurface(Theme::Surface::Badge);
    ASSERT_NE(fill, nullptr);
    ASSERT_NE(button, nullptr);
    ASSERT_NE(badge, nullptr);
    EXPECT_TRUE(fill->colorize);
    EXPECT_EQ(button->slice.pieces[4], (math::Rect2D{6.0F, 6.0F, 20.0F, 20.0F}));
    EXPECT_EQ(badge->slice.pieces[8], (math::Rect2D{8.0F, 8.0F, 4.0F, 4.0F}));
    EXPECT_EQ(theme.getSurface(Theme::Surface::Card), nullptr);
    EXPECT_EQ(loader.paths, (std::vector<std::string>{"ui/badge.png", "ui/button.png", "ui/panel.png", "ui/fill.png"}));
    ASSERT_EQ(loader.options.size(), 4U);
    EXPECT_EQ(loader.options[2].filter, graphics::Texture::Filter::Linear);
    EXPECT_EQ(loader.options[0].filter, graphics::Texture::Filter::Nearest);
}

// A mistake in a theme fails with the sentence that names the file, the key and what the key needs.
TEST_F(ThemeTest, NamesTheKeyOfEveryMistakeInATheme) {
    test::EngineFixture fixture;
    Loader loader{.texture = fixture.engine().getGraphics().createTexture(graphics::Image(16, 16, math::Color::white())), .paths = {}, .options = {}};

    // clang-format off
    const std::vector<std::pair<std::string, std::string>> cases{
        {R"([1])", R"(The file "themes/broken.json" needs an object, not [1].)"},
        {R"({"colors": {}})", R"(The file "themes/broken.json" lacks the key "name".)"},
        {R"({"name": "x", "shadows": {}})", R"(The file "themes/broken.json" has the unknown key "shadows".)"},
        {R"({"name": "x", "imageFilter": "blurry"})", R"(The key "imageFilter" of "themes/broken.json" needs "nearest", "linear" or "pixelArt", not "blurry".)"},
        {R"({"name": "x", "colors": []})", R"(The key "colors" of "themes/broken.json" needs an object, not [].)"},
        {R"({"name": "x", "colors": {"purple": "#FFFFFF"}})", R"(The key "colors" of "themes/broken.json" has the unknown key "purple".)"},
        {R"({"name": "x", "colors": {"text": "white"}})", R"(The key "colors.text" of "themes/broken.json" needs a color such as "#RRGGBB" or "#AARRGGBB", not "white".)"},
        {R"({"name": "x", "colors": {"acent": "#FFFFFF"}})", R"(The key "colors" of "themes/broken.json" has the unknown key "acent". Did you mean "accent"?)"},
        {R"({"name": "x", "tokens": {"space": {"smal": 3}}})", R"(The key "tokens.space" of "themes/broken.json" has the unknown key "smal". Did you mean "small"?)"},
        {R"({"name": "x", "fonts": {"buton": {"size": 3}}})", R"(The key "fonts" of "themes/broken.json" has the unknown key "buton". Did you mean "button"?)"},
        {R"({"name": "x", "metrics": {"height": 3}})", R"(The key "metrics" of "themes/broken.json" has the unknown key "height".)"},
        {R"({"name": "x", "metrics": {"controlHeight": -1}})", R"(The key "metrics.controlHeight" of "themes/broken.json" needs a number of 0 or more, not -1.)"},
        {R"({"name": "x", "fonts": {"huge": {"size": 3}}})", R"(The key "fonts" of "themes/broken.json" has the unknown key "huge".)"},
        {R"({"name": "x", "fonts": {"body": {"size": 0}}})", R"(The key "fonts.body.size" of "themes/broken.json" needs a number above 0, not 0.)"},
        {R"({"name": "x", "fonts": {"body": {"font": 7}}})", R"(The key "fonts.body.font" of "themes/broken.json" needs a text, not 7.)"},
        {R"({"name": "x", "fonts": {"body": {"font": ""}}})", R"(The key "fonts.body.font" of "themes/broken.json" needs the name of a font, not "".)"},
        {R"({"name": "x", "fontFiles": {"a": 3}})", R"(The key "fontFiles.a" of "themes/broken.json" needs a text, not 3.)"},
        {R"({"name": "x", "surfaces": {"floor": {"image": "a.png"}}})", R"(The key "surfaces" of "themes/broken.json" has the unknown key "floor".)"},
        {R"({"name": "x", "surfaces": {"panel": {"slice": 4}}})", R"(The file "themes/broken.json" lacks the key "surfaces.panel.image".)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "slice": [1, 2, 3]}}})", R"(The key "surfaces.panel.slice" of "themes/broken.json" needs one, two or four numbers, not [1,2,3].)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "slice": 9}}})", R"(The key "surfaces.panel.slice" of "themes/broken.json" does not fit inside the picture. The left and right borders together take at most its width, and the top and bottom borders at most its height.)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "pieces": [[0, 0, 1, 1]]}}})", R"(The key "surfaces.panel.pieces" of "themes/broken.json" needs nine rectangles, not [[0,0,1,1]].)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "source": [0, 0, 1]}}})", R"(The key "surfaces.panel.source" of "themes/broken.json" needs four numbers: x, y, width and height, not [0,0,1].)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "colorize": "yes"}}})", R"(The key "surfaces.panel.colorize" of "themes/broken.json" needs true or false, not "yes".)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "scale": 0}}})", R"(The key "surfaces.panel.scale" of "themes/broken.json" needs a number above 0, not 0.)"},
        {R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "slice": 4, "fill": "tile", "scale": 0.0001}}})", R"(The key "surfaces.panel" of "themes/broken.json" tiles an edge or the center at less than 1 unit at its scale. Each tiled piece must be at least 1 unit wide and tall.)"},
        {R"({"name": "x", "tokens": {"motion": {"springs": {"snappy": {"mass": 0}}}}})", R"(The key "tokens.motion.springs.snappy.mass" of "themes/broken.json" needs a number above 0, not 0.)"},
        {R"({"name": "x", "tokens": {"elevation": {"1": {"tint": 2}}}})", R"(The key "tokens.elevation.1.tint" of "themes/broken.json" needs a number from 0 to 1, not 2.)"},
    };
    // clang-format on

    for (const auto& [document, message] : cases) {
        const core::Json theme = core::Json::parse(document);
        try {
            static_cast<void>(Theme::fromJson(core::JsonReader(theme, "themes/broken.json"), Theme::dark(), loader.function()));
            ADD_FAILURE() << document;
        } catch (const std::invalid_argument& error) {
            EXPECT_EQ(std::string(error.what()), message);
        }
    }

    // A tiled piece without area draws nothing, so it has no least size.
    const core::Json tiled = core::Json::parse(R"({"name": "x", "surfaces": {"panel": {"image": "a.png", "slice": [0, 4], "fill": "tile", "scale": 0.5}}})");
    EXPECT_NO_THROW(static_cast<void>(Theme::fromJson(core::JsonReader(tiled, "themes/broken.json"), Theme::dark(), loader.function())));
}

} // namespace haylen::ui
