#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichTextRegistry.hpp"
#include "haylen/text/Shaper.hpp"
#include "haylen/text/Shapers.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/Typesetter.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/TestFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class RichTextComponentTest : public ::testing::Test, public test::UiFixture {
  protected:
    RichTextComponentTest() : UiFixture(imageFiles()) {}

    // Counts the runs that reach it and leaves each one to the shaper of the engine.
    class CountingShaper final : public text::Shaper {
      public:
        [[nodiscard]] bool shape(const Source&, const text::Font::Run&, std::vector<Glyph>&) override {
            ++runs;
            return false;
        }
        void releaseFont(std::uint64_t) noexcept override {}

        std::size_t runs = 0;
    };

    [[nodiscard]] static std::map<std::string, std::string> imageFiles() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(16, 16, 0xFFFFFFFFU);
        return {{"content/icons/coin.png", std::string(image.begin(), image.end())}};
    }

    [[nodiscard]] std::size_t drawnSprites() {
        return getEngine().getService<haylen::graphics2d::Renderer2D>().getStats().sprites;
    }
};

TEST_F(RichTextComponentTest, ReportsLinksAndTheirHover) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "text": "[url=go]Go on now[/url]"}]})");
    const math::Rect2D bounds = getBounds(*gui, "story");
    EXPECT_GT(bounds.width, 60.0F);

    pointer(platform::Event::Type::MouseMove, bounds.getCenter());
    frames(2);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", true}}));
    click(bounds.getCenter());
    EXPECT_EQ(findLastEvent("link").id, "story");
    EXPECT_EQ(findLastEvent("link").value, (core::Json{{"link", "go"}}));

    pointer(platform::Event::Type::MouseMove, bounds.getMin() + math::Vec2{0.0F, bounds.height + 40.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", false}}));
}

// A finger that taps so quickly that it lands and lifts within one frame still enters the link before the link opens, and leaves it after, so an app that shows both ends with what it opened.
TEST_F(RichTextComponentTest, EntersALinkBeforeAQuickTapOpensIt) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "text": "[url=go]Go on now[/url]"}]})");
    const math::Vec2 place = getBounds(*gui, "story").getCenter();
    touch(platform::Event::Type::TouchBegan, 1, place);
    touch(platform::Event::Type::TouchEnded, 1, place);
    frames(3);
    EXPECT_EQ(getEventNames(), (std::vector<std::string>{"story:linkHover", "story:link", "story:focus", "story:linkHover"}));
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", false}}));
}

// A transition moves the color of a text in every frame, which shapes none of its letters again.
TEST_F(RichTextComponentTest, KeepsItsLayoutWhileItsColorChanges) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "text": "Go [b]on[/b] now", "color": "accent"}]})");
    const auto shaper = std::make_shared<CountingShaper>();
    core::LifetimeSource owner;
    static_cast<void>(getEngine().getService<text::FontLibrary>().getTypesetter()->getShapers().add(shaper, owner.getLifetime()));
    frames(2);
    const std::size_t shaped = shaper->runs;
    EXPECT_GT(shaped, 0U);
    for (const std::string_view color : {"danger", "text", "accent"}) {
        gui->set("story", core::Json{{"color", color}});
        frames(2);
    }

    EXPECT_EQ(shaper->runs, shaped);
}

// A text that changes under the pointer takes its links along, so the app hears at once that the pointer left the one it was on, and of the link that comes to lie under the mouse at rest once it rests there.
TEST_F(RichTextComponentTest, ReportsThatThePointerLeftALinkWhoseTextChanged) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "text": "[url=go]Go on now[/url]"}]})");
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "story").getCenter());
    frames(2);
    gui->set("story", core::Json{{"text", "Go on now"}});
    frames(2);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", false}}));

    gui->set("story", core::Json{{"text", "[url=on]Go on now[/url]"}});
    frames(12);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "on"}, {"hovered", true}}));
}

// The text and its links lie inside the padding of the style of the node, so the pointer finds a link where it draws.
TEST_F(RichTextComponentTest, KeepsItsLinksInsideThePaddingOfItsStyle) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "text": "[url=go]Go on now[/url]", "style": {"padding": 30}}]})");
    const math::Rect2D bounds = getBounds(*gui, "story");
    const float line = getUi().getTheme().getFont(Theme::Font::Body).size;

    pointer(platform::Event::Type::MouseMove, bounds.getMin() + math::Vec2{36.0F, 30.0F + line * 0.5F});
    frames(2);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", true}}));

    pointer(platform::Event::Type::MouseMove, bounds.getMin() + math::Vec2{36.0F, line * 0.5F});
    frames(2);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", false}}));
}

// A GUI measures its rich text again once an icon that it shows leaves, without a change of the GUI.
TEST_F(RichTextComponentTest, MeasuresAgainOnceAnIconLeaves) {
    text::RichTextRegistry& registry = *getEngine().getService<text::TextPlugin>().getRegistry();
    const graphics::Texture image = getEngine().getGraphics().createTexture(graphics::Image(16, 16, math::Color::white()));
    const core::Connection plain = registry.addIcon("coin", {.texture = image, .size = {16.0F, 40.0F}});
    core::Connection covering = registry.addIcon("coin", {.texture = image, .size = {16.0F, 90.0F}});
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "richText", "id": "prize", "text": "[icon=coin] coins"}]})");
    frames(2);
    const float tall = getBounds(*gui, "prize").height;

    covering.disconnect();
    frames(2);
    EXPECT_FLOAT_EQ(tall - getBounds(*gui, "prize").height, 50.0F);
}

TEST_F(RichTextComponentTest, FocusesEachLinkOnceAndActivatesIt) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "autofocus": true, "text": "[url=one]One[/url] and [url=two]Two[/url]"}]})");
    frames();
    EXPECT_TRUE(isFocused(*gui, "story"));
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("link").value, (core::Json{{"link", "one"}}));

    key(input::Key::Right);
    key(input::Key::Right);
    key(input::Key::Enter);
    EXPECT_EQ(findLastEvent("link").value, (core::Json{{"link", "two"}}));
}

// A link that the reveal has not reached takes neither the pointer nor the focus, and a request for the focus waits for it.
TEST_F(RichTextComponentTest, AnswersALinkOnceItShows) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "autofocus": true, "text": "A [url=go]Go on now[/url]", "revealSpeed": 0.1}]})");
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "story").getCenter());
    frames(2);
    EXPECT_FALSE(isFocused(*gui, "story"));
    EXPECT_TRUE(getEventNames().empty());

    gui->set("story", core::Json{{"visibleCharacters", -1}});
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "story"));
    pointer(platform::Event::Type::MouseMove, getBounds(*gui, "story").getCenter() + math::Vec2{1.0F, 0.0F});
    frames(2);
    EXPECT_EQ(findLastEvent("linkHover").value, (core::Json{{"link", "go"}, {"hovered", true}}));
    click(*gui, "story");
    EXPECT_EQ(findLastEvent("link").value, (core::Json{{"link", "go"}}));
}

TEST_F(RichTextComponentTest, TakesTheFocusBeforeItFirstDraws) {
    std::shared_ptr<Gui> gui = getUi().createGui(core::Json::parse(R"({"kind": "column", "padding": 40, "children": [{"kind": "richText", "id": "story", "text": "[url=go]Go on now[/url]"}]})"), Placement::Screen);
    getUi().mount(gui);
    gui->command(getUi().getContext(), "story", "focus", core::Json::object());
    frames(2);
    EXPECT_TRUE(isFocused(*gui, "story"));
}

TEST_F(RichTextComponentTest, DrawsThroughTheRendererAndRevealsOverTime) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "richText", "id": "story", "text": "[b]abcd[/b] [img=icons/coin.png]", "revealSpeed": 30}]})");
    EXPECT_LT(drawnSprites(), 2U);
    frames(12);
    EXPECT_TRUE(getFixture().frameUntil([&] { return drawnSprites() == 5U; }));

    gui->set("story", core::Json{{"visibleCharacters", 2}});
    frames();
    EXPECT_EQ(drawnSprites(), 2U);

    gui->set("story", core::Json{{"text", "plain"}, {"revealSpeed", 0}, {"visibleCharacters", -1}, {"textAlign", "center"}, {"wrap", false}});
    frames();
    EXPECT_EQ(drawnSprites(), 5U);

    // Text without links never takes the focus.
    EXPECT_THROW(gui->command(getUi().getContext(), "story", "focus", core::Json::object()), std::invalid_argument);
    EXPECT_THROW(gui->set("story", core::Json{{"textAlign", "middle"}}), std::invalid_argument);
}

// The message of another player may hold anything, so what is no markup shows as it was written, in a text that the app sets and in one that a message of the catalog brings.
TEST_F(RichTextComponentTest, ShowsWhatIsNoMarkupAsPlainText) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "richText", "id": "story", "text": "[gg]"}]})");
    getEngine().getAccessibility().setTreeEnabled(true);
    // clang-format off
    const auto isRead = [this](std::string_view text) {
        return std::ranges::any_of(getEngine().getAccessibility().getElements(), [text](const platform::AccessibilityElement& element) { return element.label == text; });
    };
    // clang-format on
    for (const std::string_view message : {"[gg] ", "[b]never closed", "well played :[", "[/b]", "[]", "[size=big]x[/size]", "[font=missing]x[/font]"}) {
        gui->set("story", core::Json{{"text", message}});
        frames(2);
        EXPECT_TRUE(isRead(message)) << message;
        EXPECT_EQ(getEngine().getError(), nullptr);
    }

    // The next message is markup again.
    gui->set("story", core::Json{{"text", "[b]well[/b] [url=go]played[/url]"}});
    frames(2);
    EXPECT_TRUE(isRead("well played"));
}

// A dialogue skips to the end of its line with -1, and shows the same line again from its first character with 0.
TEST_F(RichTextComponentTest, SkipsItsRevealAndRevealsTheSameLineAgain) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "richText", "id": "line", "text": "abcdef", "revealSpeed": 1}]})");
    EXPECT_EQ(drawnSprites(), 0U);

    gui->set("line", core::Json{{"visibleCharacters", -1}});
    frames();
    EXPECT_EQ(drawnSprites(), 6U);

    for (int time = 0; time < 2; ++time) {
        gui->set("line", core::Json{{"text", "abcdef"}, {"visibleCharacters", 0}});
        frames();
        EXPECT_EQ(drawnSprites(), 0U);
        frames(70);
        EXPECT_EQ(drawnSprites(), 1U);
    }

    // Another property and another theme leave the reveal where it stands.
    gui->set("line", core::Json{{"wrap", false}, {"color", "accent"}});
    getUi().setTheme("light");
    frames();
    EXPECT_EQ(drawnSprites(), 1U);
}

// A message of the catalog that comes in another language shows the same share of its words, while another message starts over.
TEST_F(RichTextComponentTest, KeepsTheShareOfAMessageInAnotherLanguage) {
    localization::Catalog& catalog = getEngine().getService<localization::Catalog>();
    catalog.addTexts("en", core::JsonReader(core::Json{{"hello", "abcd"}, {"bye", "abcdefgh"}}, "locale/texts.json"));
    catalog.addTexts("pt", core::JsonReader(core::Json{{"hello", "abcdefgh"}, {"bye", "abcd"}}, "locale/texts.json"));
    catalog.setLanguage("en");
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "richText", "id": "line", "text": {"key": "hello"}, "revealSpeed": 0.1}]})");
    gui->set("line", core::Json{{"visibleCharacters", 2}});
    frames();
    EXPECT_EQ(drawnSprites(), 2U);

    catalog.setLanguage("pt");
    frames();
    EXPECT_EQ(drawnSprites(), 4U);
    gui->set("line", core::Json{{"visibleCharacters", -1}});
    frames();
    catalog.setLanguage("en");
    frames();
    EXPECT_EQ(drawnSprites(), 4U);

    gui->set("line", core::Json{{"text", {{"key", "bye"}}}});
    frames();
    EXPECT_EQ(drawnSprites(), 0U);
}

TEST_F(RichTextComponentTest, CarriesNodeTransformsToTheRenderer) {
    // A node scales around its center, and the nodes around it apply their own transform after it.
    Context& context = getUi().getContext();
    context.pushReshape({.scale = {2.0F, 2.0F}, .opacity = 0.5F}, {100.0F, 100.0F});
    context.pushReshape({.scale = {0.5F, 1.0F}, .tint = math::Color{1.0F, 0.0F, 0.0F, 1.0F}}, {10.0F, 10.0F});
    const Context::Reshape both = context.getReshape();
    EXPECT_EQ(both.scale, math::Vec2(1.0F, 2.0F));
    EXPECT_EQ(math::Vec2(10.0F, 10.0F) * both.scale + both.offset, math::Vec2(-80.0F, -80.0F));
    EXPECT_EQ(math::Vec2(30.0F, 10.0F) * both.scale + both.offset, math::Vec2(-60.0F, -80.0F));
    EXPECT_EQ(both.color, (math::Color{1.0F, 0.0F, 0.0F, 0.5F}));
    context.popReshape();
    context.popReshape();
    EXPECT_EQ(context.getReshape().scale, math::Vec2(1.0F, 1.0F));
}

} // namespace haylen::ui
