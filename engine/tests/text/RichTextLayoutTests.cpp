#include <gtest/gtest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/EmbeddedFiles.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/text/BitmapFont.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/KeyframeEffect.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::text {

class RichTextLayoutTest : public ::testing::Test {
  protected:
    // A second copy of the default font, which stands in for a real bold or italic face.
    [[nodiscard]] static std::shared_ptr<Font> copyOfDefaultFont(core::Engine& engine) {
        const std::span<const std::uint8_t> data = core::EmbeddedFiles::getDefaultFont();
        return std::make_shared<TrueTypeFont>(engine.getGraphics(), std::vector<std::uint8_t>(data.begin(), data.end()));
    }

    // A grid font of two 8 by 8 cells, the second a private use character no TrueType font draws.
    [[nodiscard]] static std::shared_ptr<Font> gridFont(core::Engine& engine) {
        const graphics::Texture texture = engine.getGraphics().createTexture(graphics::Image(16, 8, math::Color::white()));
        return std::make_shared<BitmapFont>(BitmapFont::describeGrid({.characters = "A\xEE\x80\x80", .cellWidth = 8.0F, .cellHeight = 8.0F}, texture.getSize()), std::vector<graphics::Texture>{texture});
    }

    [[nodiscard]] std::shared_ptr<RichTextRegistry> registry() {
        return fixture.engine().getService<text::TextPlugin>().getRegistry();
    }

    [[nodiscard]] FontLibrary& library() {
        return fixture.engine().getService<FontLibrary>();
    }

    [[nodiscard]] RichText make(const std::string& markup, RichTextOptions options = {}) {
        if (!options.family) {
            options.family = library().getDefaultFamily();
        }

        return {markup, std::move(options), registry()};
    }

    [[nodiscard]] Font& regular() {
        return *library().getDefaultFont();
    }

    [[nodiscard]] static const Layout::Glyph& glyphOf(const Layout& layout, char32_t codePoint, std::size_t occurrence = 0) {
        for (const Layout::Glyph& glyph : layout.glyphs) {
            if (glyph.codePoint == codePoint && occurrence-- == 0) {
                return glyph;
            }
        }

        throw std::out_of_range("The layout has no such glyph.");
    }

    test::EngineFixture fixture;
};

// Prose joins the letters of ffi into the ligatures of the default font, while text without ligatures and code keep a glyph for every letter, so a name such as ffi reads as its letters.
TEST_F(RichTextLayoutTest, JoinsLigaturesOutsideCodeUnlessTurnedOff) {
    const auto family = std::make_shared<FontFamily>(FontFamily::Faces{.regular = library().getDefaultFont(), .mono = copyOfDefaultFont(fixture.engine())});
    const std::size_t joined = make("ffi", {.family = family}).getLayout().glyphs.size();
    EXPECT_LT(joined, 3U);
    EXPECT_EQ(make("ffi", {.family = family, .ligatures = false}).getLayout().glyphs.size(), 3U);
    EXPECT_EQ(make("[code]ffi[/code] ffi", {.family = family}).getLayout().glyphs.size(), 3U + joined);
    EXPECT_EQ(regular().layout("ffi", {.size = 32.0F})->glyphs.size(), joined);
    EXPECT_EQ(regular().layout("ffi", {.size = 32.0F, .ligatures = false})->glyphs.size(), 3U);
}

TEST_F(RichTextLayoutTest, WrapsMixedSizesOnOneBaselineAndAligns) {
    RichText mixed = make("a [size=64]B[/size] c", {.size = 20.0F});
    const Layout& line = mixed.getLayout();
    EXPECT_EQ(line.lineCount, 1U);
    EXPECT_NEAR(line.size.y, regular().getLineHeight(64.0F), 0.01F);
    EXPECT_FLOAT_EQ(glyphOf(line, U'a').baseline, glyphOf(line, U'B').baseline);
    EXPECT_FLOAT_EQ(glyphOf(line, U'c').baseline, glyphOf(line, U'B').baseline);
    EXPECT_NEAR(glyphOf(line, U'B').baseline, regular().getAscent(64.0F), 0.01F);

    RichText wrapped = make("one two three four five six seven eight nine ten", {.size = 24.0F, .maxWidth = 150.0F});
    const Layout& lines = wrapped.getLayout();
    EXPECT_GT(lines.lineCount, 2U);
    EXPECT_FLOAT_EQ(lines.size.x, 150.0F);

    for (const Layout::Glyph& glyph : lines.glyphs) {
        EXPECT_LE(glyph.position.x + glyph.size.x, 155.0F);
    }

    RichText centered = make("[center]mid[/center]\n[right]end[/right]", {.size = 24.0F, .maxWidth = 400.0F});
    const Layout& aligned = centered.getLayout();
    const float left = glyphOf(aligned, U'm').position.x;
    const float right = glyphOf(aligned, U'd').position.x + glyphOf(aligned, U'd').size.x;
    EXPECT_NEAR(left + (right - left) * 0.5F, 200.0F, 4.0F);
    EXPECT_NEAR(glyphOf(aligned, U'd', 1).position.x + glyphOf(aligned, U'd', 1).size.x, 400.0F, 6.0F);

    // Filled lines reach the right edge, and the last line of the paragraph stays at the left.
    RichText filled = make("[fill]aaa bb cccc dd eeee ff gggggg h[/fill]", {.size = 24.0F, .maxWidth = 200.0F});
    const Layout& stretched = filled.getLayout();
    ASSERT_GT(stretched.lineCount, 1U);
    float firstLineRight = 0.0F;
    for (const Layout::Glyph& glyph : stretched.glyphs) {
        if (glyph.baseline == stretched.glyphs.front().baseline) {
            firstLineRight = std::max(firstLineRight, glyph.position.x + glyph.size.x);
        }
    }

    EXPECT_NEAR(firstLineRight, 200.0F, 6.0F);
    RichText unfilled = make("aaa bb cccc dd eeee ff gggggg h", {.size = 24.0F, .maxWidth = 200.0F});
    EXPECT_FLOAT_EQ(glyphOf(stretched, U'h').position.x, glyphOf(unfilled.getLayout(), U'h').position.x);

    // A word wider than the line breaks between its characters.
    RichText longWord = make("abcdefghijklmnopqrstuvwxyz", {.size = 24.0F, .maxWidth = 100.0F});
    EXPECT_GT(longWord.getLayout().lineCount, 2U);
}

TEST_F(RichTextLayoutTest, LaysOutListsRulesTablesAndDropCaps) {
    RichText list = make("[ul]one\ntwo[/ul]\n[ol type=i]x[/ol]", {.size = 20.0F});
    const Layout& items = list.getLayout();
    const Layout::Glyph& bullet = glyphOf(items, U'•');
    const Layout::Glyph& first = glyphOf(items, U'o');
    EXPECT_LT(bullet.position.x + bullet.size.x, first.position.x);
    EXPECT_FLOAT_EQ(bullet.baseline, first.baseline);
    EXPECT_NEAR(first.position.x, 30.0F, 3.0F);
    EXPECT_EQ(bullet.character, first.character);
    EXPECT_GT(glyphOf(items, U'i').position.x, glyphOf(items, U'x').position.x - 20.0F);

    RichText rule = make("above\n[hr width=50% height=3 color=red]\nbelow", {.size = 20.0F, .maxWidth = 200.0F});
    const Layout& ruled = rule.getLayout();
    const auto line = std::find_if(ruled.boxes.begin(), ruled.boxes.end(), [](const Layout::Box& box) { return box.kind == Layout::Box::Kind::Rule; });
    ASSERT_NE(line, ruled.boxes.end());
    EXPECT_FLOAT_EQ(line->rect.width, 100.0F);
    EXPECT_FLOAT_EQ(line->rect.x, 50.0F);
    EXPECT_FLOAT_EQ(line->rect.height, 3.0F);
    EXPECT_GT(glyphOf(ruled, U'b', 1).position.y, line->rect.getBottom());

    RichText table = make("[table=2][cell bg=#101010 border=white]a[/cell][cell]bbbbbb[/cell][cell]c[/cell][/table]", {.size = 20.0F});
    const Layout& cells = table.getLayout();
    EXPECT_GT(glyphOf(cells, U'b').position.x, glyphOf(cells, U'a').position.x + glyphOf(cells, U'a').size.x);
    EXPECT_GT(glyphOf(cells, U'c').baseline, glyphOf(cells, U'a').baseline);
    EXPECT_NEAR(glyphOf(cells, U'c').position.x, glyphOf(cells, U'a').position.x, 2.0F);
    EXPECT_EQ(std::count_if(cells.boxes.begin(), cells.boxes.end(), [](const Layout::Box& box) { return box.kind == Layout::Box::Kind::CellBorder; }), 4);
    EXPECT_EQ(table.getLayout(40.0F).size.x, 40.0F);

    RichText dropped = make("[dropcap]W[/dropcap]ords wrap beside the tall letter and then return under it once it ends, which takes a few more lines of words to show", {.size = 16.0F, .maxWidth = 220.0F});
    const Layout& capped = dropped.getLayout();
    const Layout::Glyph& capital = glyphOf(capped, U'W');
    EXPECT_NEAR(capital.size.y, glyphOf(capped, U'o').size.y * 3.0F, capital.size.y * 0.5F);
    EXPECT_GT(glyphOf(capped, U'o').position.x, capital.position.x + capital.size.x * 0.6F);
    EXPECT_EQ(capital.character, 0U);
    float belowLeft = capped.size.x;
    for (const Layout::Glyph& glyph : capped.glyphs) {
        if (glyph.baseline > capital.position.y + capital.size.y + 16.0F) {
            belowLeft = std::min(belowLeft, glyph.position.x);
        }
    }

    EXPECT_LT(belowLeft, capital.position.x + capital.size.x);
}

TEST_F(RichTextLayoutTest, LinesTheTopOfADropCapUpWithTheCapitalsOfItsFirstLine) {
    // A bitmap font whose capital H stands 6 pixels tall on a baseline 8 pixels below the top of its lines, which draws its glyphs from the top of their images.
    const graphics::Texture texture = fixture.engine().getGraphics().createTexture(graphics::Image(8, 8, math::Color::white()));
    BitmapFont::Description description{.size = 8.0F, .lineHeight = 10.0F, .base = 8.0F, .pages = {"page"}};
    description.characters = {{.codePoint = U'H', .source = {0.0F, 0.0F, 6.0F, 6.0F}, .offset = {0.0F, -6.0F}, .advance = 7.0F}, {.codePoint = U' ', .advance = 3.0F}};
    const auto capitals = std::make_shared<FontFamily>(FontFamily::Faces{.regular = std::make_shared<BitmapFont>(description, std::vector<graphics::Texture>{texture})});

    for (const int size : {24, 32, 40}) {
        RichText dropped = make("[dropcap size=" + std::to_string(size) + "]H[/dropcap]HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH HH", {.family = capitals, .size = 8.0F, .maxWidth = 120.0F});
        const Layout& capped = dropped.getLayout();
        const Layout::Glyph& capital = glyphOf(capped, U'H');
        const Layout::Glyph& text = glyphOf(capped, U'H', 1);
        EXPECT_FLOAT_EQ(capital.position.y, text.position.y) << "Drop cap of size " << size << ".";
        EXPECT_FLOAT_EQ(capital.baseline, text.position.y + static_cast<float>(size) * 0.75F);
        EXPECT_GE(capped.size.y, capital.baseline);

        // The lines whose capitals start above the foot of the drop cap stand beside it, and the next one returns to the left.
        for (const Layout::Line& line : capped.lines) {
            const bool beside = line.baseline - 6.0F < capital.baseline;
            EXPECT_EQ(line.box.x > capital.position.x + capital.size.x, beside) << "Drop cap of size " << size << ".";
        }
    }
}

// A layout that waits for an image stays until the image arrives, so the frames in between lay nothing out again.
TEST_F(RichTextLayoutTest, LaysOutAgainOnlyOnceAWaitedImageArrives) {
    const graphics::Texture square = fixture.engine().getGraphics().createTexture(graphics::Image(10, 10, math::Color::white()));
    bool loaded = false;
    RichText pictured = make("a[img=x.png]b", {.size = 20.0F, .images = [&](std::string_view) { return loaded ? square : graphics::Texture{}; }});
    ASSERT_TRUE(pictured.getLayout().waitingForImages);

    {
        const test::AllocationTracker allocations;
        for (int frame = 0; frame < 3; ++frame) {
            pictured.update(1.0F / 60.0F);
            static_cast<void>(pictured.getLayout());
        }

        EXPECT_EQ(allocations.getTotal(), 0U);
    }

    loaded = true;
    pictured.update(0.0F);
    EXPECT_FALSE(pictured.getLayout().waitingForImages);
    EXPECT_EQ(pictured.getLayout().images.size(), 1U);
}

TEST_F(RichTextLayoutTest, PlacesImagesAndIconsAgainstTheText) {
    const graphics::Texture wide = fixture.engine().getGraphics().createTexture(graphics::Image(20, 10, math::Color::white()));
    bool loaded = false;
    RichTextOptions options{.size = 20.0F, .images = [&](std::string_view) { return loaded ? wide : graphics::Texture{}; }};
    RichText pictured = make("a[img=x.png]b[img=x.png width=40 valign=baseline]c", options);
    EXPECT_TRUE(pictured.getLayout().waitingForImages);
    EXPECT_TRUE(pictured.getLayout().images.empty());
    EXPECT_EQ(pictured.getCharacterCount(), 5U);

    loaded = true;
    pictured.update(0.0F);
    const Layout& laid = pictured.getLayout();
    ASSERT_EQ(laid.images.size(), 2U);
    EXPECT_FALSE(laid.waitingForImages);
    EXPECT_EQ(laid.images[0].rect.getSize(), math::Vec2(20.0F, 10.0F));
    EXPECT_EQ(laid.images[1].rect.getSize(), math::Vec2(40.0F, 20.0F));
    EXPECT_FLOAT_EQ(laid.images[1].rect.getBottom(), glyphOf(laid, U'c').baseline);
    EXPECT_LT(laid.images[0].rect.getBottom(), glyphOf(laid, U'b').baseline);
    EXPECT_FLOAT_EQ(laid.characters[2].box.x, laid.images[0].rect.getRight());

    const core::Connection jump = registry()->addIcon("jump", {.texture = wide});
    RichText iconic = make("press [icon=jump] now", {.size = 30.0F});
    ASSERT_EQ(iconic.getLayout().images.size(), 1U);
    EXPECT_EQ(iconic.getLayout().images[0].rect.getSize(), math::Vec2(60.0F, 30.0F));
    EXPECT_THROW(static_cast<void>(make("[icon=missing]").getLayout()), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(make("[img=a.png]").getLayout()), std::invalid_argument);
}

// The icon added last under a name answers until it is disconnected, blocked or its owner ends, and text laid out before lays out again with the icon that answers then.
TEST_F(RichTextLayoutTest, LaysOutAgainOnceAnIconLeaves) {
    const graphics::Texture wide = fixture.engine().getGraphics().createTexture(graphics::Image(20, 10, math::Color::white()));
    core::Connection plain = registry()->addIcon("jump", {.texture = wide, .size = {10.0F, 10.0F}});
    RichText text = make("[icon=jump]", {.size = 20.0F});
    // clang-format off
    const auto width = [&text] {
        return text.getLayout().images.at(0).rect.width;
    };
    // clang-format on
    EXPECT_EQ(width(), 10.0F);

    core::LifetimeSource owner;
    core::Connection covering = registry()->addIcon("jump", {.texture = wide, .size = {30.0F, 10.0F}}, owner.getLifetime());
    EXPECT_EQ(width(), 30.0F);
    covering.setBlocked(true);
    EXPECT_EQ(width(), 10.0F);
    covering.setBlocked(false);
    EXPECT_EQ(width(), 30.0F);
    owner.end();
    EXPECT_FALSE(covering.isConnected());
    EXPECT_EQ(width(), 10.0F);

    plain.disconnect();
    EXPECT_THROW(static_cast<void>(text.getLayout()), std::invalid_argument);
}

// An icon with one side alone keeps the shape of its region, as an image of the markup does, and one whose sides no layout holds is refused.
TEST_F(RichTextLayoutTest, ShapesAnIconThatNamesOneSideByItsRegion) {
    const graphics::Texture wide = fixture.engine().getGraphics().createTexture(graphics::Image(20, 10, math::Color::white()));
    static_cast<void>(registry()->addIcon("broad", {.texture = wide, .size = {40.0F, 0.0F}}));
    static_cast<void>(registry()->addIcon("tall", {.texture = wide, .source = {0.0F, 0.0F, 5.0F, 10.0F}, .size = {0.0F, 40.0F}}));
    RichText text = make("[icon=broad][icon=tall]");
    EXPECT_EQ(text.getLayout().images.at(0).rect.getSize(), math::Vec2(40.0F, 20.0F));
    EXPECT_EQ(text.getLayout().images.at(1).rect.getSize(), math::Vec2(20.0F, 40.0F));

    EXPECT_THROW(static_cast<void>(registry()->addIcon("odd", {.texture = wide, .size = {NAN, 10.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(registry()->addIcon("odd", {.texture = wide, .size = {-1.0F, 10.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(registry()->addIcon("odd", {.texture = wide, .source = {0.0F, 0.0F, INFINITY, 10.0F}})), std::invalid_argument);
}

TEST_F(RichTextLayoutTest, HitTestsLinksAndHints) {
    RichText linked = make("go [url=home]to the home page[/url] or [hint=A tip]here[/hint]", {.size = 20.0F, .maxWidth = 120.0F});
    const Layout& laid = linked.getLayout();
    ASSERT_GE(laid.links.size(), 2U);

    for (const Layout::Area& area : laid.links) {
        EXPECT_EQ(linked.getLinkAt(area.rect.getCenter()), "home");
    }

    EXPECT_FALSE(linked.getLinkAt({1.0F, 1.0F}));
    ASSERT_EQ(laid.hints.size(), 1U);
    EXPECT_EQ(linked.getHintAt(laid.hints[0].rect.getCenter()), "A tip");
    EXPECT_FALSE(linked.getHintAt(laid.links[0].rect.getCenter()));

    const auto underlines = std::count_if(laid.boxes.begin(), laid.boxes.end(), [](const Layout::Box& box) { return box.kind == Layout::Box::Kind::Underline; });
    EXPECT_EQ(static_cast<std::size_t>(underlines), laid.links.size());
    RichText plain = make("[url=x]link[/url]", {.underlineLinks = false});
    EXPECT_TRUE(plain.getLayout().boxes.empty());
}

// Every piece of a wrapped link answers once its first character shows, which is its drop cap where it has one, and none before that.
TEST_F(RichTextLayoutTest, AnswersLinksAndHintsOnceTheirFirstCharacterShows) {
    RichText typed = make("go [url=home]to the home page[/url] or [hint=A tip]here[/hint]", {.size = 20.0F, .maxWidth = 120.0F, .revealSpeed = 1.0F});
    const Layout laid = typed.getLayout();
    ASSERT_GE(laid.links.size(), 2U);
    typed.setVisibleCharacters(3);
    EXPECT_FALSE(typed.getLinkAt(laid.links[0].rect.getCenter()));
    EXPECT_FALSE(typed.getFrame().links[0].visible);

    typed.setVisibleCharacters(4);
    for (const Layout::Area& area : laid.links) {
        EXPECT_EQ(typed.getLinkAt(area.rect.getCenter()), "home");
    }

    EXPECT_TRUE(typed.getFrame().links[1].visible);
    EXPECT_FALSE(typed.getHintAt(laid.hints[0].rect.getCenter()));
    EXPECT_FALSE(typed.getFrame().hints[0].visible);
    typed.setVisibleCharacters(typed.getCharacterCount());
    EXPECT_EQ(typed.getHintAt(laid.hints[0].rect.getCenter()), "A tip");

    RichText capped = make("[url=tale][dropcap]O[/dropcap]nce upon a time[/url]", {.revealSpeed = 1.0F});
    const math::Vec2 rest = capped.getLayout().links[0].rect.getCenter();
    EXPECT_FALSE(capped.getLinkAt(rest));
    capped.setVisibleCharacters(1);
    EXPECT_EQ(capped.getLinkAt(rest), "tale");
}

TEST_F(RichTextLayoutTest, RunsEffectsDeterministically) {
    RichText first = make("[wave amp=50 freq=2]wave[/wave] still");
    RichText second = make("[wave amp=50 freq=2]wave[/wave] still");
    first.update(0.25F);
    second.update(0.1F);
    second.update(0.15F);
    const Layout& laid = first.getLayout();
    const Layout& moved = first.getFrame();
    for (std::size_t index = 0; index < moved.glyphs.size(); ++index) {
        EXPECT_NEAR(moved.glyphs[index].position.y, second.getFrame().glyphs[index].position.y, 0.0001F);
    }

    const Layout::Glyph& w = glyphOf(laid, U'w');
    EXPECT_NEAR(glyphOf(moved, U'w').position.y - w.position.y, std::sin(2.0F * 0.25F + w.position.x / 50.0F) * 5.0F, 0.001F);
    EXPECT_FLOAT_EQ(glyphOf(moved, U's').position.y, glyphOf(laid, U's').position.y);

    // clang-format off
    registry()->addEffect("everyOther", [](const Effect::Run& run, const Effect::Parameters& parameters) {
        const auto step = static_cast<std::size_t>(parameters.getNumber("step", 2.0F));
        for (Effect::Glyph& glyph : run.glyphs) {
            glyph.visible = glyph.index % step == 0;
        }
    });
    // clang-format on
    RichText skipping = make("[everyOther]abcd[/everyOther][fade start=0 length=4]wxyz[/fade]");
    const Layout& skipped = skipping.getFrame();
    EXPECT_TRUE(glyphOf(skipped, U'a').visible);
    EXPECT_FALSE(glyphOf(skipped, U'b').visible);
    EXPECT_TRUE(glyphOf(skipped, U'c').visible);
    EXPECT_FLOAT_EQ(glyphOf(skipped, U'w').color.a, 1.0F);
    EXPECT_FLOAT_EQ(glyphOf(skipped, U'y').color.a, 0.5F);

    for (const char* effect : {"shake", "tornado", "rainbow", "pulse"}) {
        RichText animated = make(std::string("[") + effect + "]ab[/" + effect + "]");
        animated.update(0.3F);
        const Layout& frame = animated.getFrame();
        const bool changed = frame.glyphs[0].position != animated.getLayout().glyphs[0].position || frame.glyphs[0].color != animated.getLayout().glyphs[0].color;
        EXPECT_TRUE(changed) << effect;
    }

    try {
        static_cast<void>(make("ok\n  [nope]x[/nope]"));
        FAIL() << "An unregistered effect must be reported.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "Rich text markup at line 2, column 3: The markup \"[nope]\" is neither a tag nor a registered text effect.");
    }

    RichText broken = make("[wave amp=loud]x[/wave]");
    EXPECT_THROW(static_cast<void>(broken.getFrame()), std::invalid_argument);
    EXPECT_THROW(registry()->addEffect("haylen.wave", [](const Effect::Run&, const Effect::Parameters&) {}), std::invalid_argument);
    EXPECT_THROW(registry()->addEffect("b", [](const Effect::Run&, const Effect::Parameters&) {}), std::invalid_argument);
    EXPECT_THROW(registry()->addEffect("gradient", [](const Effect::Run&, const Effect::Parameters&) {}), std::invalid_argument);

    // An effect whose owner ended reads as absent for new markup and frees its name for the next registration, and the text that took it shows plain glyphs from its next frame, while an effect without an owner stays until its connection ends.
    core::LifetimeSource owner;
    // clang-format off
    const core::Connection hiding = registry()->addEffect("hide", [](const Effect::Run& run, const Effect::Parameters&) {
        for (Effect::Glyph& glyph : run.glyphs) {
            glyph.visible = false;
        }
    }, owner.getLifetime());
    core::Connection unowned = registry()->addEffect("blank", [](const Effect::Run& run, const Effect::Parameters&) {
        for (Effect::Glyph& glyph : run.glyphs) {
            glyph.visible = false;
        }
    });
    // clang-format on
    RichText hidden = make("[hide]ab[/hide][blank]cd[/blank]");
    EXPECT_FALSE(glyphOf(hidden.getFrame(), U'a').visible);
    EXPECT_FALSE(glyphOf(hidden.getFrame(), U'c').visible);
    owner.end();
    EXPECT_EQ(registry()->findEffect("hide"), nullptr);
    hidden.update(1.0F / 60.0F);
    EXPECT_TRUE(glyphOf(hidden.getFrame(), U'a').visible);
    EXPECT_FALSE(glyphOf(hidden.getFrame(), U'c').visible);
    EXPECT_THROW(static_cast<void>(make("[hide]ab[/hide]")), std::invalid_argument);
    EXPECT_FALSE(hiding.isConnected());
    EXPECT_TRUE(unowned.isConnected());
    EXPECT_NE(registry()->findEffect("blank"), nullptr);

    const core::Connection again = registry()->addEffect("hide", [](const Effect::Run&, const Effect::Parameters&) {});
    EXPECT_NE(registry()->findEffect("hide"), nullptr);
    EXPECT_NE(registry()->findEffect("blank"), nullptr);

    // The effect added last under a name answers, also for text that took the one before, which answers again once the last one leaves.
    core::Connection covering = registry()->addEffect("blank", [](const Effect::Run&, const Effect::Parameters&) {});
    EXPECT_TRUE(glyphOf(hidden.getFrame(), U'c').visible);
    covering.disconnect();
    EXPECT_FALSE(glyphOf(hidden.getFrame(), U'c').visible);
    unowned.disconnect();
    EXPECT_EQ(registry()->findEffect("blank"), nullptr);
    EXPECT_TRUE(glyphOf(hidden.getFrame(), U'c').visible);
}

// An effect of an app answers the name of a built-in one until its connection ends, also in text that shows, while the full name always runs the built-in one.
TEST_F(RichTextLayoutTest, AnswersTheNameOfABuiltInEffectWithTheOneOfAnApp) {
    RichText text = make("[wave]ab[/wave][haylen.wave]cd[/haylen.wave]");
    text.update(0.1F);
    const Layout before = text.getFrame();
    // clang-format off
    core::Connection covering = registry()->addEffect("wave", [](const Effect::Run& run, const Effect::Parameters&) {
        for (Effect::Glyph& glyph : run.glyphs) {
            glyph.visible = false;
        }
    });
    // clang-format on
    const std::vector<std::string> names = registry()->getEffectNames();
    EXPECT_NE(std::ranges::find(names, "wave"), names.end());
    EXPECT_NE(std::ranges::find(names, "haylen.wave"), names.end());

    const Layout& covered = text.getFrame();
    EXPECT_FALSE(glyphOf(covered, U'a').visible);
    EXPECT_TRUE(glyphOf(covered, U'c').visible);
    EXPECT_EQ(glyphOf(covered, U'c').position.y, glyphOf(before, U'c').position.y);

    covering.disconnect();
    EXPECT_TRUE(glyphOf(text.getFrame(), U'a').visible);
    EXPECT_EQ(registry()->getEffectNames(), (std::vector<std::string>{"fade", "pulse", "rainbow", "shake", "tornado", "wave"}));
}

// An effect runs once for each tag and frame over every glyph of the tag, and a frame of effects allocates nothing once the text has drawn.
TEST_F(RichTextLayoutTest, RunsEachEffectOnceOverTheGlyphsOfItsTag) {
    std::size_t runs = 0;
    std::size_t glyphs = 0;
    // clang-format off
    const core::Connection tallying = registry()->addEffect("tally", [&runs, &glyphs](const Effect::Run& run, const Effect::Parameters&) {
        ++runs;
        glyphs += run.glyphs.size();
    });
    // clang-format on
    RichText tallied = make("[tally]ab[/tally] [tally]cde[/tally]");
    static_cast<void>(tallied.getFrame());
    EXPECT_EQ(runs, 2U);
    EXPECT_EQ(glyphs, 5U);

    RichText moving = make("[wave][tally]abc[/tally][/wave] [shake]de[/shake] [rainbow]f[/rainbow]");
    moving.update(1.0F / 60.0F);
    static_cast<void>(moving.getFrame());
    const test::AllocationTracker allocations;
    for (int frame = 0; frame < 3; ++frame) {
        moving.update(1.0F / 60.0F);
        static_cast<void>(moving.getFrame());
    }

    EXPECT_EQ(allocations.getTotal(), 0U);
}

// A text that an app shows for months, such as the title of a kiosk, moves as smoothly as in its first minute.
TEST_F(RichTextLayoutTest, MovesItsEffectsSmoothlyAfterMonths) {
    std::vector<double> times;
    const core::Connection noting = registry()->addEffect("note", [&times](const Effect::Run& run, const Effect::Parameters&) { times.push_back(run.time); });
    const KeyframeEffect looping({.keys = {{.time = 0.0F}, {.time = 1.0F, .offset = {0.0F, -10.0F}}}});
    const core::Connection loop = registry()->addEffect("loop", [looping](const Effect::Run& run, const Effect::Parameters& parameters) { looping.apply(run, parameters); });

    RichText text = make("[note]a[/note][loop]b[/loop][wave amp=100 freq=1]c[/wave]");
    const Layout laid = text.getLayout();
    text.update(8'388'608.0F);
    static_cast<void>(text.getFrame());
    text.update(0.25F);
    const Layout& frame = text.getFrame();
    ASSERT_EQ(times.size(), 2U);
    EXPECT_EQ(times[1] - times[0], 0.25);
    EXPECT_NEAR(glyphOf(frame, U'b').position.y - glyphOf(laid, U'b').position.y, -2.5F, 0.001F);
    EXPECT_NEAR(glyphOf(frame, U'c').position.y - glyphOf(laid, U'c').position.y, std::sin(8'388'608.25 + glyphOf(laid, U'c').position.x / 50.0) * 10.0, 0.001);
}

// A keyframe effect moves every glyph along its keys, each glyph later than the one before it by the stagger, multiplies its color, and plays faster with the attribute speed.
TEST_F(RichTextLayoutTest, PlaysTheKeysOfAKeyframeEffect) {
    const KeyframeEffect rising({.keys = {{.time = 0.0F}, {.time = 1.0F, .offset = {0.0F, -10.0F}, .color = {1.0F, 1.0F, 1.0F, 0.5F}}}, .stagger = 0.5F, .loop = false});
    const KeyframeEffect looping({.keys = {{.time = 0.0F}, {.time = 1.0F, .offset = {0.0F, -10.0F}}}});
    const core::Connection rise = registry()->addEffect("rise", [rising](const Effect::Run& run, const Effect::Parameters& parameters) { rising.apply(run, parameters); });
    const core::Connection loop = registry()->addEffect("loop", [looping](const Effect::Run& run, const Effect::Parameters& parameters) { looping.apply(run, parameters); });

    RichText text = make("[rise]ab[/rise][rise speed=2]c[/rise][loop]d[/loop]");
    text.update(0.5F);
    const Layout laid = text.getLayout();
    const Layout& halfway = text.getFrame();
    EXPECT_NEAR(glyphOf(halfway, U'a').position.y - glyphOf(laid, U'a').position.y, -5.0F, 0.001F);
    EXPECT_NEAR(glyphOf(halfway, U'a').color.a, glyphOf(laid, U'a').color.a * 0.75F, 0.001F);
    EXPECT_NEAR(glyphOf(halfway, U'b').position.y - glyphOf(laid, U'b').position.y, 0.0F, 0.001F);
    EXPECT_NEAR(glyphOf(halfway, U'c').position.y - glyphOf(laid, U'c').position.y, -10.0F, 0.001F);
    EXPECT_NEAR(glyphOf(halfway, U'd').position.y - glyphOf(laid, U'd').position.y, -5.0F, 0.001F);

    text.update(1.0F);
    const Layout& later = text.getFrame();
    EXPECT_NEAR(glyphOf(later, U'a').position.y - glyphOf(laid, U'a').position.y, -10.0F, 0.001F);
    EXPECT_NEAR(glyphOf(later, U'b').position.y - glyphOf(laid, U'b').position.y, -10.0F, 0.001F);
    EXPECT_NEAR(glyphOf(later, U'd').position.y - glyphOf(laid, U'd').position.y, -5.0F, 0.001F);

    EXPECT_THROW(KeyframeEffect(KeyframeEffect::Options{}), std::invalid_argument);
    EXPECT_THROW(KeyframeEffect({.keys = {{.time = 1.0F}, {.time = 0.5F}}}), std::invalid_argument);
    EXPECT_THROW(KeyframeEffect({.keys = {{.time = 0.0F}}, .stagger = -1.0F}), std::invalid_argument);
    EXPECT_THROW(KeyframeEffect({.keys = {{.time = 0.0F, .offset = {0.0F, NAN}}}}), std::invalid_argument);
}

// The attributes of an effect take only finite numbers, so an infinite or undefined amplitude is reported like any other value that is no number, and one that would move a glyph past every number is refused.
TEST_F(RichTextLayoutTest, RefusesEffectNumbersThatAreNotFinite) {
    const Effect::Parameters parameters("wave", {{"amp", "inf"}, {"freq", "nan"}, {"speed", "2"}});
    EXPECT_THROW(static_cast<void>(parameters.getNumber("amp", 1.0F)), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(parameters.getNumber("freq", 1.0F)), std::invalid_argument);
    EXPECT_FLOAT_EQ(parameters.getNumber("speed", 1.0F), 2.0F);
    EXPECT_THROW(static_cast<void>(make("[wave amp=1e38]a[/wave]").getFrame()), std::invalid_argument);
}

// A shake of any rate over any time steps through whole steps, so its glyphs stay at finite places.
TEST_F(RichTextLayoutTest, ShakesAtAnyRateOverAnyTime) {
    RichText shaking = make("[shake rate=3e38]ab[/shake]");
    shaking.update(10.0F);
    const Layout& frame = shaking.getFrame();
    EXPECT_TRUE(std::isfinite(frame.glyphs[0].position.x));
    EXPECT_TRUE(std::isfinite(frame.glyphs[0].position.y));
}

// A hanging indent keeps the first line of a paragraph at its start and moves the lines it wraps onto further in, as wrapped code reads.
TEST_F(RichTextLayoutTest, HangsTheWrappedLinesOfAParagraph) {
    RichText hung = make("[p hang=2]first words wrap onto more lines that start further in than the first[/p]", {.size = 20.0F, .maxWidth = 240.0F});
    const Layout& layout = hung.getLayout();
    ASSERT_GT(layout.lines.size(), 2U);
    EXPECT_NEAR(layout.lines[0].box.x, 0.0F, 1.0F);

    for (std::size_t index = 1; index < layout.lines.size(); ++index) {
        EXPECT_NEAR(layout.lines[index].box.x, 2.0F * 1.5F * 20.0F, 1.0F) << index;
        EXPECT_LE(layout.lines[index].box.getRight(), 240.0F + 1.0F) << index;
    }

    EXPECT_THROW(static_cast<void>(make("[p hang=wide]x[/p]")), std::invalid_argument);
}

// The default family draws mono text with the monospace font of the engine, so code in rich text keeps every character at one width and shows no ligature.
TEST_F(RichTextLayoutTest, DrawsCodeInTheMonospaceFontOfTheDefaultFamily) {
    RichText narrow = make("[code]iiiiffi[/code]", {.size = 20.0F});
    RichText wide = make("[code]MMMMMMM[/code]", {.size = 20.0F});
    EXPECT_FLOAT_EQ(narrow.getLayout().size.x, wide.getLayout().size.x);
    EXPECT_EQ(narrow.getLayout().glyphs.size(), 7U);
}

// A table stands at the indent of the block around it, like the paragraphs and rules there.
TEST_F(RichTextLayoutTest, IndentsTablesWithTheirBlock) {
    RichText plain = make("[table=1][cell]x[/cell][/table]");
    RichText indented = make("[p indent=2][table=1][cell]x[/cell][/table][/p]");
    EXPECT_GT(glyphOf(indented.getLayout(), U'x').position.x, glyphOf(plain.getLayout(), U'x').position.x);
}

// A marker stands right before the start of the text of its item on whichever side the text aligns, and the table of an interface that reads from right to left starts at the right whatever its words.
TEST_F(RichTextLayoutTest, KeepsMarkersAndColumnsWithTheSideTheTextAlignsTo) {
    const std::string list = "[ul]one\nmore words[/ul]";
    RichText left = make(list, {.size = 20.0F, .maxWidth = 400.0F});
    const float gap = glyphOf(left.getLayout(), U'o').position.x - glyphOf(left.getLayout(), U'•').position.x;
    for (const Alignment align : {Alignment::Center, Alignment::Right}) {
        RichText moved = make(list, {.size = 20.0F, .maxWidth = 400.0F, .align = align});
        const Layout& laid = moved.getLayout();
        EXPECT_GT(glyphOf(laid, U'•').position.x, 100.0F);
        EXPECT_NEAR(glyphOf(laid, U'o').position.x - glyphOf(laid, U'•').position.x, gap, 0.5F);
    }

    RichText table = make("[table=2][cell]a[/cell][cell]b[/cell][/table]", {.size = 20.0F, .maxWidth = 400.0F, .tableDirection = Direction::RightToLeft});
    EXPECT_GT(glyphOf(table.getLayout(), U'a').position.x, glyphOf(table.getLayout(), U'b').position.x);
    EXPECT_GT(glyphOf(table.getLayout(), U'b').position.x, 300.0F);
}

TEST_F(RichTextLayoutTest, RevealsLikeATypewriter) {
    RichText typed = make("ab[pause=1]cd [speed=2]ef[/speed]", {.revealSpeed = 10.0F});
    EXPECT_EQ(typed.getVisibleCharacters(), 0U);
    EXPECT_TRUE(typed.isRevealing());
    typed.update(0.25F);
    EXPECT_EQ(typed.getVisibleCharacters(), 2U);
    typed.update(1.0F);
    EXPECT_EQ(typed.getVisibleCharacters(), 2U);
    typed.update(0.1F);
    EXPECT_EQ(typed.getVisibleCharacters(), 3U);

    // The last two characters take half the time each.
    typed.update(0.22F);
    EXPECT_EQ(typed.getVisibleCharacters(), 6U);
    typed.update(0.1F);
    EXPECT_EQ(typed.getVisibleCharacters(), 7U);
    EXPECT_FALSE(typed.isRevealing());
    typed.setMarkup(typed.getMarkup());
    EXPECT_FALSE(typed.isRevealing());

    typed.setVisibleCharacters(1);
    EXPECT_TRUE(glyphOf(typed.getFrame(), U'a').visible);
    EXPECT_FALSE(glyphOf(typed.getFrame(), U'b').visible);
    typed.update(0.1F);
    EXPECT_EQ(typed.getVisibleCharacters(), 2U);
    typed.setVisibleRatio(0.5F);
    EXPECT_EQ(typed.getVisibleCharacters(), 4U);
    EXPECT_FLOAT_EQ(typed.getVisibleRatio(), 4.0F / 7.0F);

    // Backgrounds and lines follow the revealed text.
    RichText underlined = make("[u]abcdef[/u]");
    underlined.setVisibleCharacters(3);
    const Layout& partial = underlined.getFrame();
    ASSERT_EQ(partial.boxes.size(), 1U);
    EXPECT_NEAR(partial.boxes[0].rect.getRight(), partial.characters[2].box.getRight(), 0.001F);
    EXPECT_LT(partial.boxes[0].rect.width, underlined.getLayout().boxes[0].rect.width);
    underlined.setVisibleCharacters(0);
    EXPECT_FALSE(underlined.getFrame().boxes[0].visible);
    underlined.setVisibleCharacters(100);
    EXPECT_EQ(&underlined.getFrame(), &underlined.getLayout());
    EXPECT_THROW(underlined.update(-1.0F), std::invalid_argument);
}

// Another look of the text keeps the count that shows and the part of the wait for the next character that passed, also when it changes in every frame.
TEST_F(RichTextLayoutTest, KeepsItsRevealWhenItsOptionsChange) {
    RichText typed = make("abcdef", {.revealSpeed = 1.0F});
    typed.update(2.5F);
    for (int frame = 0; frame < 4; ++frame) {
        RichTextOptions options = typed.getOptions();
        options.size += 1.0F;
        typed.setOptions(std::move(options));
        EXPECT_EQ(typed.getVisibleCharacters(), 2U);
        typed.update(0.1F);
    }

    typed.update(0.15F);
    EXPECT_EQ(typed.getVisibleCharacters(), 3U);

    // Twice the speed leaves half of the time to wait.
    typed.update(0.45F);
    RichTextOptions faster = typed.getOptions();
    faster.revealSpeed = 2.0F;
    typed.setOptions(std::move(faster));
    typed.update(0.2F);
    EXPECT_EQ(typed.getVisibleCharacters(), 3U);
    typed.update(0.1F);
    EXPECT_EQ(typed.getVisibleCharacters(), 4U);

    RichTextOptions still = typed.getOptions();
    still.revealSpeed = 0.0F;
    typed.setOptions(std::move(still));
    EXPECT_FALSE(typed.isRevealing());

    // A text that shows whole stays whole with a layout of more characters, such as one that takes a ligature apart.
    RichText joined = make("office", {.revealSpeed = 1.0F});
    joined.update(100.0F);
    const std::size_t count = joined.getCharacterCount();
    RichTextOptions apart = joined.getOptions();
    apart.ligatures = false;
    joined.setOptions(std::move(apart));
    EXPECT_GT(joined.getCharacterCount(), count);
    EXPECT_FALSE(joined.isRevealing());
}

// A color that changes in every frame colors the letters, the lines and the rules in the places they have, as a text made in that color, and leaves the colors of the markup alone.
TEST_F(RichTextLayoutTest, KeepsItsLayoutWhileItsColorChanges) {
    const std::string markup = "[u]ab[/u] [s][color=red]cd[/color][/s] [alpha=0.5]ef[/alpha]\n[hr]\n[table=2][cell][hr color=blue][/cell][cell]x\n[hr][/cell][/table]";
    RichText animated = make(markup);
    ASSERT_FALSE(animated.getLayout().glyphs.empty());
    static_cast<void>(animated.getFrame());
    const std::uint64_t revision = animated.getFrameRevision();
    for (int step = 1; step <= 10; ++step) {
        animated.setColor({static_cast<float>(step) * 0.1F, 0.25F, 0.5F, 1.0F});
        static_cast<void>(animated.getFrame());
    }

    EXPECT_EQ(animated.getLayoutCount(), 1U);
    EXPECT_EQ(animated.getFrameRevision(), revision + 10U);

    RichText made = make(markup, {.color = {1.0F, 0.25F, 0.5F, 1.0F}});
    const Layout& expected = made.getLayout();
    const Layout& laid = animated.getLayout();
    ASSERT_EQ(laid.glyphs.size(), expected.glyphs.size());
    for (std::size_t index = 0; index < laid.glyphs.size(); ++index) {
        EXPECT_EQ(laid.glyphs[index].color, expected.glyphs[index].color) << index;
    }

    ASSERT_EQ(laid.boxes.size(), expected.boxes.size());
    EXPECT_EQ(std::ranges::count(laid.boxes, Layout::Box::Kind::Rule, &Layout::Box::kind), 3);
    for (std::size_t index = 0; index < laid.boxes.size(); ++index) {
        EXPECT_EQ(laid.boxes[index].color, expected.boxes[index].color) << index;
    }
}

TEST_F(RichTextLayoutTest, SelectsFallbackGlyphsAndSynthesizesStyles) {
    const std::shared_ptr<Font> grid = gridFont(fixture.engine());
    const std::shared_ptr<Font> bold = copyOfDefaultFont(fixture.engine());
    const auto family = std::make_shared<FontFamily>(FontFamily::Faces{.regular = library().getDefaultFont(), .fallbacks = {grid}});
    RichText mixed = make("a\U0000E000 [b]b[/b][i]i[/i][b][i]x[/i][/b]", {.family = family, .size = 16.0F});
    const Layout& laid = mixed.getLayout();
    EXPECT_EQ(laid.looks[glyphOf(laid, U'\U0000E000').look].font, grid.get());
    EXPECT_EQ(laid.looks[glyphOf(laid, U'a').look].font, family->getFaces().regular.get());

    const Layout::Look& synthesizedBold = laid.looks[glyphOf(laid, U'b').look];
    EXPECT_NEAR(synthesizedBold.weight, 16.0F * 0.03F, 0.0001F);
    EXPECT_FLOAT_EQ(synthesizedBold.skew, 0.0F);
    EXPECT_FLOAT_EQ(laid.looks[glyphOf(laid, U'i').look].skew, 0.2F);
    EXPECT_GT(laid.looks[glyphOf(laid, U'x').look].weight, 0.0F);
    EXPECT_GT(laid.looks[glyphOf(laid, U'x').look].skew, 0.0F);

    const auto withBold = std::make_shared<FontFamily>(FontFamily::Faces{.regular = family->getFaces().regular, .bold = bold});
    RichText real = make("[b]b[/b][b][i]x[/i][/b][code]c[/code]", {.family = withBold});
    const Layout& faces = real.getLayout();
    EXPECT_EQ(faces.looks[glyphOf(faces, U'b').look].font, bold.get());
    EXPECT_FLOAT_EQ(faces.looks[glyphOf(faces, U'b').look].weight, 0.0F);
    EXPECT_EQ(faces.looks[glyphOf(faces, U'x').look].font, bold.get());
    EXPECT_FLOAT_EQ(faces.looks[glyphOf(faces, U'x').look].skew, 0.2F);
    EXPECT_EQ(faces.looks[glyphOf(faces, U'c').look].font, family->getFaces().regular.get());

    // A bitmap font cannot move its edge, so its synthetic bold draws twice a native pixel apart.
    RichText pixel = make("[b]A[/b]", {.family = std::make_shared<FontFamily>(FontFamily::Faces{.regular = grid}), .size = 16.0F});
    const Layout::Look& embolden = pixel.getLayout().looks[pixel.getLayout().glyphs[0].look];
    EXPECT_FLOAT_EQ(embolden.weight, 0.0F);
    EXPECT_FLOAT_EQ(embolden.emboldenOffset, 2.0F);

    RichText named = make("[font=pixel]A[/font]", {.fonts = [&](std::string_view name) { return name == "pixel" ? std::make_shared<FontFamily>(FontFamily::Faces{.regular = grid}) : nullptr; }});
    EXPECT_EQ(named.getLayout().looks[named.getLayout().glyphs[0].look].font, grid.get());
    EXPECT_THROW(static_cast<void>(make("[font=other]A[/font]").getLayout()), std::invalid_argument);
    EXPECT_THROW(FontFamily(FontFamily::Faces{}), std::invalid_argument);
}

} // namespace haylen::text
