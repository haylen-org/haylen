#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <functional>
#include <map>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/2d/graphics/DrawList2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/localization/LocalizationPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ImageLibrary.hpp"
#include "haylen/ui/Navigation.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "runtime/headless/Device.hpp"
#include "support/AllocationTracker.hpp"
#include "support/ComponentFixture.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

class ComponentAssetTest : public ::testing::Test, public test::ComponentFixture {
  protected:
    ComponentAssetTest()
        : ComponentFixture({
              {"content/ui/icon.png", test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFF0000U))},
              {"content/ui/panel.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))},
              {"content/ui/fill.png", test::TestFiles::toText(test::TestFiles::pngImage(8, 8, 0xFFFFFFFFU))},
              {"content/fonts/ui.ttf", test::TestFiles::toText(core::EmbeddedFiles::getDefaultFont())},
              // clang-format off
              {"content/themes/wood.json", R"({"name": "wood", "fontFiles": {"ui": "fonts/ui.ttf"}, "fonts": {"title": {"font": "ui", "size": 64}},
                  "surfaces": {"panel": {"image": "ui/panel.png", "slice": 8}, "button": {"image": "ui/panel.png", "slice": 8, "padding": 4}, "track": {"image": "ui/panel.png", "slice": 4, "padding": 4},
                      "trackFill": {"image": "ui/fill.png", "slice": 2, "colorize": true}, "stickBase": {"image": "ui/panel.png", "slice": 8, "colorize": true}, "tooltip": {"image": "ui/panel.png", "slice": 8, "padding": 6}}})"},
              // clang-format on
              {"content/ui/mark.png", test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFFFFFFU))},
              {"content/ui/dot.png", test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFFFFFFU))},
              {"content/ui/row.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))},
              {"content/ui/hover.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))},
              {"content/ui/bar.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))},
              {"content/ui/body.png", test::TestFiles::toText(test::TestFiles::pngImage(24, 24, 0xFFFFFFFFU))},
              {"content/ui/close.png", test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFF0000U))},
              {"content/ui/closing.png", test::TestFiles::toText(test::TestFiles::pngImage(16, 16, 0xFFFF0000U))},
              // clang-format off
              {"content/themes/plates.json", R"({"name": "plates", "surfaces": {"radio": {"image": "ui/mark.png"}, "radioSelected": {"image": "ui/dot.png"}, "cellSelected": {"image": "ui/row.png", "slice": 8},
                  "cellHover": {"image": "ui/hover.png", "slice": 8}, "titleBar": {"image": "ui/bar.png", "slice": 8, "padding": [10, 16, 12, 16]}, "toast": {"image": "ui/panel.png", "slice": 8, "padding": 20},
                  "window": {"image": "ui/body.png", "slice": 8}, "close": {"image": "ui/close.png"}, "closeHover": {"image": "ui/closing.png"}}})"},
              // clang-format on
              {"content/themes/broken.json", R"({"name": "broken", "fonts": {"body": {"font": "missing"}}})"},
              {"content/themes/sharp.json", R"({"name": "sharp", "imageFilter": "nearest"})"},
              {"content/i18n/en.json", R"({"menu": {"play": "Play {n}"}})"},
          }) {}

    // Draws a frame and returns where each texture drawn through the 2D renderer landed, since every draw of a texture starts with a quad named after it and the quads after it belong to the same draw until a text starts another one.
    std::map<std::string, math::Rect2D, std::less<>> drawFrame() {
        std::map<std::string, math::Rect2D, std::less<>> drawn;
        graphics2d::Renderer2D& renderer = getEngine().getService<haylen::graphics2d::Renderer2D>();
        // clang-format off
        core::Connection overlay = renderer.addCanvasOverlay([&drawn](graphics2d::Renderer2D& drawing) {
            std::string current;
            drawing.visitDrawn([&](const graphics2d::Renderer2D::Drawn& quad) {
                if (quad.text) {
                    current.clear();
                    return;
                }

                current = quad.label.empty() ? current : std::string(quad.label);
                const math::Rect2D bounds = math::Geometry2D::bounds(quad.corners);
                const auto found = drawn.find(current);
                drawn.insert_or_assign(current, found == drawn.end() ? bounds : found->second.merged(bounds));
            });
        });
        // clang-format on
        fixture->frames(1);
        overlay.disconnect();
        return drawn;
    }

    // Returns whether the box of a node paints a shape of the color over the framed image of its theme surface.
    [[nodiscard]] static bool coversImage(const Component& component, math::Color color) {
        const std::span<const graphics2d::DrawList2D::Command> commands = component.getLayer(PaintLayer::Highlight).getDraws().getCommands();
        const auto isImage = [](const graphics2d::DrawList2D::Command& command) { return std::holds_alternative<graphics2d::DrawList2D::NineSlice>(command); };
        const auto image = std::ranges::find_if(commands, isImage);
        // clang-format off
        return std::any_of(image, commands.end(), [color](const graphics2d::DrawList2D::Command& command) {
            const auto* shape = std::get_if<graphics2d::DrawList2D::Shape>(&command);
            return shape != nullptr && shape->shape.color == color;
        });
        // clang-format on
    }
};

TEST_F(ComponentAssetTest, LoadsImagesThemesAndTranslations) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "image", "id": "icon", "image": "ui/icon.png", "scale": 2}, {"kind": "icon", "image": "ui/icon.png", "color": "accent"}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return getBounds(*gui, "icon").width > 0.0F; }));
    EXPECT_EQ(getBounds(*gui, "icon").getSize(), math::Vec2(32.0F, 32.0F));

    getUi().loadTheme(getEngine(), "themes/wood.json", "light");
    getUi().setTheme("wood");
    EXPECT_EQ(getUi().getTheme().getName(), "wood");
    EXPECT_EQ(getUi().getThemes(), (std::vector<std::string>{"dark", "darkHighContrast", "debug", "light", "lightHighContrast", "wood"}));
    mount(R"({"kind": "panel", "children": [{"kind": "button", "text": "Wood"}, {"kind": "progress", "value": 0.5, "tone": "danger"}, {"kind": "pageHeader", "title": "Big"}, {"kind": "touchStick", "action": "move"}]})");
    frames(2);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_THROW(static_cast<void>(getUi().loadTheme(getEngine(), "themes/broken.json")), assets::LoadError);
    EXPECT_THROW(getUi().setTheme("marble"), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(getUi().loadTheme(getEngine(), "themes/wood.json", "marble")), assets::LoadError);

    // A theme file is an asset of its own, which registers its theme on the base that its option names.
    const auto wood = getEngine().getAssets().load<std::shared_ptr<const Theme>>("theme", "themes/wood.json", core::Json{{"base", "light"}});
    EXPECT_EQ(wood->getName(), "wood");
    EXPECT_THROW(static_cast<void>(getEngine().getAssets().load<std::shared_ptr<const Theme>>("theme", "themes/wood.json", core::Json{{"base", 3}})), assets::LoadError);

    getEngine().getService<localization::LocalizationPlugin>().loadFolder("i18n");
    EXPECT_EQ(getUi().getContext().getText({.literal = {}, .key = "menu.play", .arguments = core::Variant::fromMap({{"n", core::Variant::fromInteger(2)}})}), "Play 2");
    EXPECT_EQ(getUi().getContext().getText({.literal = "plain"}), "plain");

    mount(R"({"kind": "image", "image": "ui/missing.png"})");
    ASSERT_TRUE(fixture->frameUntil([&] { return getUi().getImages().findFailure("ui/missing.png", getUi().getImageFilter()) != nullptr; }));
    EXPECT_EQ(getEngine().getError(), nullptr);
}

// Two owners hold one file, whose theme leaves with the last of them, and loading the file again brings it back.
TEST_F(ComponentAssetTest, TakesAThemeFileOutWithTheLastOwnerThatHoldsIt) {
    const auto isKnown = [this] { return getUi().findTheme("wood") != nullptr; };
    core::LifetimeSource menu;
    core::LifetimeSource play;
    getUi().loadTheme(getEngine(), "themes/wood.json", "dark", menu.getLifetime());
    getUi().loadTheme(getEngine(), "themes/wood.json", "dark", menu.getLifetime());
    core::Connection loaded = getUi().loadTheme(getEngine(), "themes/wood.json", "dark", play.getLifetime());
    getUi().setTheme("wood");
    menu.end();
    frames(2);
    EXPECT_TRUE(isKnown());

    loaded.disconnect();
    frames(2);
    EXPECT_FALSE(isKnown());
    EXPECT_EQ(getUi().getTheme().getName(), "dark");

    getUi().loadTheme(getEngine(), "themes/wood.json", "dark", play.getLifetime());
    EXPECT_TRUE(isKnown());
    frames(2);
    EXPECT_EQ(getUi().getTheme().getName(), "wood");
}

TEST_F(ComponentAssetTest, LoadsImagesWithTheFilterOfTheTheme) {
    const auto loaded = [&] { return getUi().getContext().getImage("ui/icon.png", {16.0F, 16.0F}); };
    ASSERT_TRUE(fixture->frameUntil([&] { return loaded().isValid(); }));
    EXPECT_EQ(loaded().getOptions().filter, graphics::Texture::Filter::Linear);

    getUi().loadTheme(getEngine(), "themes/sharp.json");
    getUi().setTheme("smooth");
    EXPECT_FALSE(loaded().isValid());
    ASSERT_TRUE(fixture->frameUntil([&] { return loaded().isValid(); }));
    EXPECT_EQ(loaded().getOptions().filter, graphics::Texture::Filter::Nearest);
}

// A picture that the app has no file for yet, such as the cover of a song without one, shows nothing.
TEST_F(ComponentAssetTest, ShowsNothingForAPictureWithoutAFile) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "icon"}, {"kind": "imageView", "width": 100, "height": 100}, {"kind": "image", "id": "cover", "image": "ui/icon.png"}, {"kind": "imageButton", "id": "open", "image": "ui/icon.png"}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return !test::UiFixture::inspect(getUi()).images.empty(); }));
    gui->set("cover", {{"image", ""}});
    gui->set("open", {{"image", ""}});
    frames(3);
    EXPECT_TRUE(test::UiFixture::inspect(getUi()).images.empty());
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentAssetTest, PressesImageButtons) {
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "imageButton", "id": "start", "image": "ui/icon.png", "hoverImage": "ui/panel.png", "text": "Go", "scale": 4}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return getBounds(*gui, "start").width == 64.0F; }));
    click(*gui, "start");
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"start:click"}));
    EXPECT_EQ(getEngine().getError(), nullptr);
}

TEST_F(ComponentAssetTest, DrawsCarouselArrowsAbovePagesThatFillIt) {
    auto gui = mount(R"({"kind": "carousel", "id": "pages", "height": 300, "arrows": true, "indicators": false, "children": [{"kind": "image", "image": "ui/icon.png", "fit": "cover"}, {"kind": "label", "text": "Two"}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/icon.png"); }));

    // The arrows are shapes of the highlight layer, which the carousel plays after the place of its children, so the replay draws them over the pages.
    const Component& pages = test::UiFixture::getComponent(*gui, "pages");
    const DrawList& paint = pages.getPaint();
    const std::span<const graphics2d::DrawList2D::Command> over = paint.getDraws().getCommands().subspan(paint.findChildren());
    // clang-format off
    EXPECT_TRUE(std::ranges::any_of(over, [](const graphics2d::DrawList2D::Command& command) {
        const auto* mark = std::get_if<graphics2d::DrawList2D::Mark>(&command);
        return mark != nullptr && DrawList::findLayer(*mark) == PaintLayer::Highlight;
    }));
    // clang-format on
    EXPECT_GT(pages.getLayer(PaintLayer::Highlight).getDraws().count<graphics2d::DrawList2D::Shape>(), 0U);
}

// Once a GUI has drawn, its frames allocate nothing more than frames without it: the texts, rich texts, shapes, nine-slices and fades of the frame live in storage that frames reuse, and literal texts reach the draws without copies.
TEST_F(ComponentAssetTest, DrawsFramesWithoutAllocating) {
    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    // clang-format off
    const auto measure = [this] {
        frames(5);
        const test::AllocationTracker tracker;
        frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure();

    // clang-format off
    auto gui = mount(R"({"kind": "scroll", "height": 1000, "children": [{"kind": "column", "padding": 20, "children": [
        {"kind": "pageHeader", "id": "header", "title": "Settings of the whole app", "caption": "Everything that the app lets you change"},
        {"kind": "label", "text": "A label whose text is longer than a short string", "wrap": false},
        {"kind": "label", "text": "A label that wraps its text over the lines it needs to show it all"},
        {"kind": "row", "children": [{"kind": "button", "text": "Accept everything"}, {"kind": "chip", "text": "Filter chip"}, {"kind": "badge", "text": "12"}, {"kind": "image", "image": "ui/icon.png"}]},
        {"kind": "panel", "children": [{"kind": "slider", "value": 0.4}, {"kind": "rangeSlider", "low": 0.2, "high": 0.6}, {"kind": "progress", "value": 0.3, "text": "Downloading the new levels"}]},
        {"kind": "toggle", "text": "Music and sound effects", "checked": true}, {"kind": "checkbox", "text": "Show the hints of every level", "checked": true},
        {"kind": "textField", "value": "Typed text in the field", "placeholder": "Name"}, {"kind": "secretField", "value": "A secret phrase"},
        {"kind": "numberField", "value": 42}, {"kind": "stepper", "value": 3},
        {"kind": "combo", "items": [{"id": "a", "text": "Alpha channel"}, {"id": "b", "text": "Beta"}], "selected": "a"},
        {"kind": "segmentedControl", "items": [{"id": "a", "text": "Alpha"}, {"id": "b", "text": "Beta"}, {"id": "c", "text": "Gamma"}], "selected": "a"},
        {"kind": "radioGroup", "items": [{"id": "a", "text": "Alpha channel only"}, {"id": "b", "text": "Beta"}], "selected": "a"},
        {"kind": "circularProgress", "value": 0.6, "text": "60%"},
        {"kind": "tabs", "items": [{"id": "a", "text": "General settings"}, {"id": "b", "text": "Audio"}], "selected": "a", "children": [{"kind": "label", "text": "Tab one"}, {"kind": "label", "text": "Tab two"}]},
        {"kind": "list", "items": [{"id": "a", "text": "First row of the list", "image": "ui/icon.png"}, {"id": "b", "text": "Second row of the list", "image": "ui/icon.png", "iconColor": "accent"}]},
        {"kind": "card", "style": {"colors": {"raised": "accentBackground", "text": "accentText"}}, "children": [{"kind": "richText", "text": "Some [b]bold[/b] and [color=#ff0000]red[/color] text inside a card"}]},
        {"kind": "settingsRow", "label": "Volume of the music", "caption": "Applies to every scene", "children": [{"kind": "slider", "value": 0.5}]},
        {"kind": "alert", "title": "Heads up", "message": "Something needs your attention right now"},
        {"kind": "table", "columns": [{"text": "Name of the player"}, {"text": "Score"}], "rows": [{"id": "one", "cells": ["Player number one", "120"]}]},
        {"kind": "tree", "items": [{"id": "root", "text": "Root of the tree", "children": [{"id": "leaf", "text": "Leaf"}]}]},
        {"kind": "emptyState", "title": "Nothing here yet", "message": "Add something to see it here"},
        {"kind": "divider"}, {"kind": "statusIndicator", "text": "Online and ready", "tone": "success"}, {"kind": "avatar", "name": "Ana Lima"},
        {"kind": "label", "text": {"key": "settings.audio.title.of.the.screen"}},
        {"kind": "richText", "text": "Read the [url=https://example.com/terms]terms of the service[/url] before you start"},
        {"kind": "stepper", "items": [{"id": "a", "text": "The easiest difficulty"}, {"id": "b", "text": "The hardest difficulty"}], "selected": "a"},
        {"kind": "formField", "label": "The name that the board shows", "required": true, "children": [{"kind": "textField", "placeholder": "Name"}]},
        {"kind": "keyCapture", "value": "key:leftShift"}, {"kind": "numberField", "value": 123456789012345678901234567890.5, "decimals": 2},
        {"kind": "window", "title": "A window with a long title", "x": 100, "y": 100, "width": 500, "height": 300}
    ]}]})");
    // clang-format on
    frames(30);
    EXPECT_EQ(getEngine().getError(), nullptr);
    EXPECT_GT(getBounds(*gui, "header").height, 0.0F);
    EXPECT_FALSE(getUi().getBackend().getFades().empty());
    EXPECT_EQ(measure(), empty);

    // The elements that screen readers read build every frame without allocating once they settled.
    fixture->device().setAccessibilityTreeWanted(true);
    EXPECT_EQ(measure(), empty);
    EXPECT_GT(getEngine().getAccessibility().getElements().size(), 30U);
}

TEST_F(ComponentAssetTest, DrawsTogglesInTheirTrackInEveryState) {
    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "toggle", "id": "sound", "checked": true}]})");

    // A switch that is on fills the groove of its track, whose frame stays around the fill.
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/fill.png"); }));
    EXPECT_TRUE(drawFrame().contains("ui/panel.png"));

    // A switch that is off keeps the same track, with an empty groove.
    click(*gui, "sound");
    frames(30);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"sound:change"}));
    const auto off = drawFrame();
    EXPECT_TRUE(off.contains("ui/panel.png"));
    EXPECT_FALSE(off.contains("ui/fill.png"));
}

// A switch that turned while it was hidden shows at its side at once, since only a turn that the person sees slides.
TEST_F(ComponentAssetTest, ShowsASwitchThatTurnedWhileItWasHiddenAtItsSide) {
    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "toggle", "id": "sound", "checked": true}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/fill.png"); }));

    gui->set("sound", {{"visible", false}});
    frames(2);
    gui->set("sound", {{"visible", true}, {"checked", false}});
    const auto shown = drawFrame();
    EXPECT_TRUE(shown.contains("ui/panel.png"));
    EXPECT_FALSE(shown.contains("ui/fill.png"));
}

// The track of a switch keeps its place and its size while the switch turns, and the fill of the on state covers the same groove in every frame of the animation instead of growing or shrinking across it.
TEST_F(ComponentAssetTest, KeepsTheTrackOfASwitchStillWhileItTurns) {
    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "toggle", "id": "sound", "checked": true}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/fill.png"); }));
    const auto steady = drawFrame();
    ASSERT_TRUE(steady.contains("ui/panel.png"));
    const math::Rect2D track = steady.at("ui/panel.png");
    const math::Rect2D groove = steady.at("ui/fill.png");
    EXPECT_EQ(groove, track.inset(math::Insets::uniform(4.0F)));

    click(*gui, "sound");
    int faded = 0;
    for (int frame = 0; frame < 30; ++frame) {
        const auto turning = drawFrame();
        ASSERT_TRUE(turning.contains("ui/panel.png"));
        EXPECT_EQ(turning.at("ui/panel.png"), track) << frame;

        if (turning.contains("ui/fill.png")) {
            EXPECT_EQ(turning.at("ui/fill.png"), groove) << frame;
            ++faded;
        }
    }

    EXPECT_GT(faded, 0);
    EXPECT_FALSE(drawFrame().contains("ui/fill.png"));
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"sound:change"}));
}

// The image of a theme surface that does not colorize shows no tint, so a toolbar button that is checked paints the selection over its image, while one that is not checked paints the image alone. A theme without the image fills the box with the selection once.
TEST_F(ComponentAssetTest, PaintsTheSelectionOverTheImageOfACheckedToolbarButton) {
    // clang-format off
    auto gui = mount(R"({"kind": "row", "padding": 20, "gap": 20, "children": [
        {"kind": "button", "id": "bold", "text": "Bold", "variant": "toolbar", "checked": true},
        {"kind": "button", "id": "plain", "text": "Plain", "variant": "toolbar"}
    ]})");
    // clang-format on
    frames(2);
    const Component& bold = test::UiFixture::getComponent(*gui, "bold");
    const Component& plain = test::UiFixture::getComponent(*gui, "plain");
    EXPECT_EQ(bold.getStyle().getNode().box.background.color, getUi().getContext().getColor(Theme::Color::Selection));
    EXPECT_EQ(bold.getStyle().getNode().imageCover, math::Color::transparent());

    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/panel.png"); }));
    EXPECT_EQ(bold.getLayer(PaintLayer::Highlight).getDraws().count<graphics2d::DrawList2D::NineSlice>(), 1U);
    EXPECT_EQ(plain.getLayer(PaintLayer::Highlight).getDraws().count<graphics2d::DrawList2D::NineSlice>(), 1U);

    const math::Color selection = getUi().getContext().getColor(Theme::Color::Selection);
    EXPECT_TRUE(coversImage(bold, selection));
    EXPECT_FALSE(coversImage(plain, selection));
}

TEST_F(ComponentAssetTest, PaintsTooltipsWithTheThemeSurface) {
    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "label", "id": "hint", "text": "Axe", "tooltip": "Chops trees", "align": "start"}]})");
    EXPECT_FALSE(drawFrame().contains("ui/panel.png"));

    // Only the tooltip draws with the surface, so the surface shows once the tooltip opens over the label, below and after the mouse.
    const math::Vec2 mouse = getBounds(*gui, "hint").getCenter();
    pointer(platform::Event::Type::MouseMove, mouse);
    frames(45);
    const auto drawn = drawFrame();
    ASSERT_TRUE(drawn.contains("ui/panel.png"));
    EXPECT_GT(drawn.at("ui/panel.png").x, mouse.x);
    EXPECT_GT(drawn.at("ui/panel.png").y, mouse.y);
}

TEST_F(ComponentAssetTest, ShowsATooltipAfterTheMouseWhereItFitsAndBelowItByTheEdge) {
    getUi().loadTheme(getEngine(), "themes/wood.json");
    getUi().setTheme("wood");
    frames();
    const math::Rect2D display = getUi().getBackend().getDisplayRect();
    ASSERT_GT(display.width, 0.0F);
    const std::string start = std::to_string(static_cast<int>(display.width * 0.6F));
    auto gui = mount(R"({"kind": "stack", "children": [{"kind": "label", "id": "axe", "text": "Axe", "tooltip": "Chops trees", "position": "absolute", "inset": {"top": 40, "start": )" + start + R"(}}, {"kind": "label", "id": "saw", "text": "Saw", "tooltip": "Cuts planks", "position": "absolute", "inset": {"top": 40, "end": 0}}]})");

    // A mouse on the right half of the display with room after it keeps the tooltip after it.
    const math::Vec2 axe = getBounds(*gui, "axe").getCenter();
    ASSERT_GT(axe.x, display.getCenter().x);
    ASSERT_LT(axe.x, display.x + display.width * 0.75F);
    pointer(platform::Event::Type::MouseMove, axe);
    frames(45);
    const auto beside = drawFrame();
    ASSERT_TRUE(beside.contains("ui/panel.png"));
    EXPECT_GT(beside.at("ui/panel.png").x, axe.x);
    EXPECT_GT(beside.at("ui/panel.png").y, axe.y);

    // A mouse by the right edge, with no room after it, shows the tooltip below it inside the display.
    const math::Vec2 saw = getBounds(*gui, "saw").getCenter();
    pointer(platform::Event::Type::MouseMove, saw);
    frames(45);
    const auto below = drawFrame();
    ASSERT_TRUE(below.contains("ui/panel.png"));
    EXPECT_LE(below.at("ui/panel.png").getRight(), display.getRight());
    EXPECT_GT(below.at("ui/panel.png").y, saw.y);
}

TEST_F(ComponentAssetTest, DrawsRadioMarksWithTheirSurfaces) {
    getUi().loadTheme(getEngine(), "themes/plates.json");
    getUi().setTheme("plates");
    mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "radioGroup", "items": [{"id": "easy", "text": "Easy"}, {"id": "hard", "text": "Hard"}], "selected": "easy"}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/dot.png"); }));
    const auto drawn = drawFrame();
    const float size = getUi().getTheme().getMetric(Theme::Metric::ChoiceSize);
    ASSERT_TRUE(drawn.contains("ui/mark.png"));
    EXPECT_EQ(drawn.at("ui/dot.png").getSize(), math::Vec2(size, size));
    EXPECT_EQ(drawn.at("ui/mark.png").getSize(), math::Vec2(size, size));
    EXPECT_GT(drawn.at("ui/mark.png").y, drawn.at("ui/dot.png").getBottom());
}

TEST_F(ComponentAssetTest, HighlightsTheRowsOfListsWithTheCellSurfaces) {
    getUi().loadTheme(getEngine(), "themes/plates.json");
    getUi().setTheme("plates");
    auto gui = mount(R"({"kind": "column", "padding": 20, "children": [{"kind": "list", "id": "crew", "width": 400, "height": 300, "items": [{"id": "ana", "text": "Ana"}, {"id": "leo", "text": "Leo"}], "selected": "ana"}]})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/row.png"); }));
    const math::Rect2D chosen = drawFrame().at("ui/row.png");
    EXPECT_FLOAT_EQ(chosen.height, getUi().getTheme().getMetric(Theme::Metric::ListRowHeight));
    EXPECT_FLOAT_EQ(chosen.y, getBounds(*gui, "crew").y);

    pointer(platform::Event::Type::MouseMove, {chosen.getCenter().x, chosen.getCenter().y + chosen.height});
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/hover.png"); }));
    EXPECT_EQ(drawFrame().at("ui/hover.png"), chosen.translated({0.0F, chosen.height}));
}

TEST_F(ComponentAssetTest, FramesTheTitlesOfWindowsAndDialogsWithTheTitleBar) {
    getUi().loadTheme(getEngine(), "themes/plates.json");
    getUi().setTheme("plates");
    auto gui = mount(R"({"kind": "window", "id": "bag", "title": "Bag", "x": 100, "y": 100, "width": 500, "height": 400})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/bar.png"); }));
    const math::Rect2D window = getBounds(*gui, "bag");
    EXPECT_EQ(drawFrame().at("ui/bar.png"), math::Rect2D(window.x, window.y, window.width, getUi().getTheme().getMetric(Theme::Metric::WindowTitleHeight)));

    getUi().unmount(*gui);
    gui = mount(R"({"kind": "dialog", "id": "quit", "title": "Quit?", "message": "Progress is saved.", "buttons": [{"id": "no", "text": "Stay"}]})");
    frames(30);
    const math::Rect2D dialog = getBounds(*gui, "quit");
    const float padding = getUi().getTheme().getMetric(Theme::Metric::PanelPadding);
    const float title = Typography::measureParagraph(getUi().getContext(), Theme::Font::Heading, "Quit?", dialog.width).y;

    // The body of a card in the middle of the screen starts at a whole unit.
    const math::Rect2D bar = drawFrame().at("ui/bar.png");
    EXPECT_EQ(bar.x, dialog.x + padding);
    EXPECT_NEAR(bar.y, dialog.y + padding, 0.5F);
    EXPECT_EQ(bar.width, dialog.width - padding * 2.0F);
    EXPECT_EQ(bar.height, title + 22.0F);
}

TEST_F(ComponentAssetTest, CapsWindowsWithTheTitleBarAndTheirCloseButtonOfTheTheme) {
    getUi().loadTheme(getEngine(), "themes/plates.json");
    getUi().setTheme("plates");
    auto gui = mount(R"({"kind": "window", "id": "bag", "title": "Bag", "x": 100, "y": 100, "width": 500, "height": 400, "closable": true})");
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/close.png"); }));
    const math::Rect2D window = getBounds(*gui, "bag");
    const float header = getUi().getTheme().getMetric(Theme::Metric::WindowTitleHeight);
    const float side = header - 10.0F - 12.0F;
    const math::Rect2D button = math::Rect2D(window.getRight() - 16.0F - side, window.y + 10.0F, side, side).expanded(-side * 0.15F);
    const auto covers = [&button](const math::Rect2D& drawn) { return (drawn.getMin() - button.getMin()).getLength() + (drawn.getMax() - button.getMax()).getLength() < 0.01F; };
    EXPECT_EQ(drawFrame().at("ui/body.png"), math::Rect2D(window.x, window.y + header * 0.5F, window.width, window.height - header * 0.5F));
    EXPECT_TRUE(covers(drawFrame().at("ui/close.png")));

    pointer(platform::Event::Type::MouseMove, button.getCenter());
    ASSERT_TRUE(fixture->frameUntil([&] { return drawFrame().contains("ui/closing.png"); }));
    EXPECT_TRUE(covers(drawFrame().at("ui/closing.png")));
    EXPECT_FALSE(drawFrame().contains("ui/close.png"));
    click(button.getCenter());
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"bag:close"}));
}

// A theme that paints messages with an image keeps their text inside the padding of the image, which screen readers find as the frame of the alert.
TEST_F(ComponentAssetTest, KeepsTheTextOfMessagesInsideThePaddingOfTheirSurface) {
    fixture->device().setAccessibilityTreeWanted(true);
    static_cast<void>(getUi().getNavigation().showMessage({{"text", "Saved"}, {"duration", 0}}));
    // clang-format off
    const auto measure = [this] {
        const auto& trees = fixture->device().getAccessibilityTrees();
        if (trees.empty()) {
            throw std::runtime_error("The platform received no accessibility tree.");
        }

        const std::vector<platform::AccessibilityElement>& elements = trees.back().elements;
        const auto found = std::ranges::find(elements, platform::AccessibilityElement::Role::Alert, &platform::AccessibilityElement::role);
        return found == elements.end() ? 0.0F : found->bounds.height;
    };
    // clang-format on
    frames(30);
    const float flat = measure();
    EXPECT_GT(flat, 0.0F);

    getUi().loadTheme(getEngine(), "themes/plates.json");
    getUi().setTheme("plates");
    frames(2);
    EXPECT_FLOAT_EQ(measure(), flat + 40.0F);
}

} // namespace haylen::ui
