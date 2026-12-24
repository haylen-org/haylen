#include <gtest/gtest.h>
#include <lua.hpp>

#include <map>
#include <string>
#include <vector>

#include "2d/graphics/RichText2DBinding.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextOptions.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/FontCollection.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::lua::text {

class TextTest : public ::testing::Test {
  protected:
    // A bitmap font, an image, the Hebrew test font, the color emoji test font and font family files that name them.
    [[nodiscard]] static std::map<std::string, std::string> fontFiles() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(32, 16, 0xFFFFFFFFU);
        const std::string png(image.begin(), image.end());
        const std::string bmfont = "info face=\"Pixel\" size=8\ncommon lineHeight=10 base=8 pages=1\npage id=0 file=\"pixel.png\"\nchar id=65 x=0 y=0 width=8 height=8 xoffset=0 yoffset=0 xadvance=9 page=0\nchar id=66 x=8 y=0 width=8 height=8 xoffset=0 yoffset=0 xadvance=9 page=0\nkerning first=65 second=66 amount=-1\n";
        const std::vector<std::uint8_t> hebrew = test::FontCollection::read("noto-sans-hebrew-regular.ttf");
        const std::vector<std::uint8_t> emoji = test::FontCollection::read("noto-color-emoji-regular.ttf");
        return {{"content/fonts/pixel.fnt", bmfont}, {"content/fonts/pixel.png", png}, {"content/images/coin.png", png}, {"content/fonts/hebrew.ttf", {hebrew.begin(), hebrew.end()}}, {"content/fonts/emoji.ttf", {emoji.begin(), emoji.end()}}, {"content/fonts/ui.fontfamily", R"({"regular": "fonts/hebrew.ttf", "bold": "fonts/pixel.fnt", "fallbacks": ["fonts/emoji.ttf"], "systemFonts": false})"}, {"content/fonts/plain.fontfamily", R"({"regular": "fonts/hebrew.ttf"})"}, {"content/fonts/heavy.fontfamily", R"({"regular": "fonts/hebrew.ttf", "heavy": "fonts/pixel.fnt"})"}, {"content/fonts/faceless.fontfamily", R"({"bold": "fonts/hebrew.ttf"})"}, {"content/fonts/picture.fontfamily", R"({"regular": "images/coin.png"})"}, {"content/fonts/hollow.fontfamily", R"({"regular": "fonts/hebrew.ttf", "fallbacks": [""]})"}};
    }

    void SetUp() override {
        fixture.runLua("graphics = require('haylen.graphics') graphics2d = require('haylen.graphics2d') assets = require('haylen.assets') ui = require('haylen.ui') font = graphics2d.defaultFont()");
    }

    std::string lua(const std::string& source) {
        return fixture.lua(source);
    }

    // Runs the Lua body inside a scene render callback for one frame and reports the first error.
    std::string render(const std::string& body) {
        fixture.runLua("require('haylen.scene').clear() renderError = nil require('haylen.scene').push({render = function() local ok, message = pcall(function() " + body + " end) if not ok then renderError = message end end})");
        fixture.frames(1);
        return lua("return tostring(renderError)");
    }

    test::LuaFixture fixture{fontFiles()};
};

// Text joins the letters of ffi into the ligatures of the default font unless its style or its rich text turns ligatures off.
TEST_F(TextTest, TurnsLigaturesOff) {
    EXPECT_EQ(lua("return tostring(#font:layout('ffi', {size = 32}).quads < 3) .. ' ' .. #font:layout('ffi', {size = 32, ligatures = false}).quads"), "true 3");
    EXPECT_EQ(lua("local rich = graphics2d.newRichText('ffi', {ligatures = false}) local before = rich.ligatures rich.ligatures = true return tostring(before) .. ' ' .. tostring(rich.ligatures)"), "false true");
}

// The functions of segmentation answer byte offsets of the UTF-8 text from 0: a letter with its accent is one grapheme, a space lets a line break after it, and Latin and Greek letters are two runs.
TEST_F(TextTest, SegmentsTextByTheRulesOfUnicode) {
    fixture.runLua("text = require('haylen.text')");
    EXPECT_EQ(lua("return table.concat(text.graphemes('e\\u{301}a'), ',') .. ' ' .. #text.graphemes('')"), "0,3 0");
    EXPECT_EQ(lua("local found = text.lineBreaks('go home', {language = 'en'}) local lines = text.lineBreaks('a\\nb') return found[1].offset .. ' ' .. found[1].kind .. ' ' .. lines[1].offset .. ' ' .. lines[1].kind"), "3 allowed 2 mandatory");
    EXPECT_EQ(lua("local runs = text.scripts('abc\\u{3B1}\\u{3B2}') return #runs .. ' ' .. runs[1].from .. ' ' .. runs[1].to .. ' ' .. runs[1].script .. ' ' .. runs[2].from .. ' ' .. runs[2].to .. ' ' .. runs[2].script"), "2 0 3 Latn 3 7 Grek");
    EXPECT_EQ(lua("local ok, message = pcall(text.lineBreaks, 'go', {locale = 'en'}) return message:match('Unknown.*')"), "Unknown option \"locale\".");
}

// A script changes how the engine splits text with a table of one or more methods, text laid out before lays out again when the segmenter comes and when its owner ends, and the methods that the table lacks stay with the engine.
TEST_F(TextTest, SplitsTextByTheRulesOfASegmenterOfAScript) {
    // clang-format off
    fixture.runLua(R"(text = require('haylen.text')
        function lines(value) return font:layout(value, {size = 20}).lineCount end
        before = lines('a|b')
        crosses = {segmentLines = function(self, value, language, found, write)
            for _, place in ipairs(found) do write(place) end
            local at = value:find('|', 1, true)
            if at then write({offset = at, kind = 'mandatory'}) end
            return at ~= nil
        end}
        owner = {}
        connection = text.addLanguageSegmenter(crosses, {owner = owner}))");
    // clang-format on
    EXPECT_EQ(lua("return before .. ' ' .. lines('a|b') .. ' ' .. lines('ab') .. ' ' .. #text.graphemes('ab') .. ' ' .. tostring(connection.connected)"), "1 2 1 2 true");
    fixture.runLua("owner = nil connection = nil collectgarbage() collectgarbage()");
    fixture.frames(1);
    EXPECT_EQ(lua("return lines('a|b')"), "1");
    EXPECT_NE(lua("text.addLanguageSegmenter({segmentWords = function() end})").find("The language segmenter needs one of the methods \"segmentScripts\", \"segmentCharacters\" and \"segmentLines\"."), std::string::npos);
    EXPECT_NE(lua("text.addLanguageSegmenter(crosses, {owned = {}})").find("Unknown option \"owned\"."), std::string::npos);
}

// Text with the style option `code`, or rich text with the option of the same name, breaks only between the tokens of its code, so a string that fits on a line stays whole.
TEST_F(TextTest, BreaksCodeBetweenTokens) {
    fixture.runLua("function widest(layout) local width = 0 for _, quad in ipairs(layout.quads) do width = math.max(width, quad.position.x + quad.size.x) end return width end");
    EXPECT_EQ(lua("local width = font:layout(\"f('a b', 'c\", {size = 32}).size.x + 2 local prose = font:layout(\"f('a b', 'c d')\", {size = 32, maxWidth = width, balance = 'none'}) local code = font:layout(\"f('a b', 'c d')\", {size = 32, maxWidth = width, balance = 'none', code = true}) return prose.lineCount .. ' ' .. code.lineCount .. ' ' .. tostring(widest(code) < widest(prose))"), "2 2 true");
    EXPECT_EQ(lua("local rich = graphics2d.newRichText(\"f('a b c')\", {code = true}) local before = rich.code rich.code = false return tostring(before) .. ' ' .. tostring(rich.code)"), "true false");
}

// The style option `balance` and the rich text option of the same name choose how wrapped lines share their words, which by default keeps the last line from holding one word alone.
TEST_F(TextTest, BalancesWrappedLines) {
    fixture.runLua("function widest(layout) local width = 0 for _, quad in ipairs(layout.quads) do width = math.max(width, quad.position.x + quad.size.x) end return width end");
    EXPECT_EQ(lua("local width = font:layout('one two three four five six', {size = 32}).size.x + 4 local greedy = font:layout('one two three four five six seven', {size = 32, maxWidth = width, balance = 'none'}) local last = font:layout('one two three four five six seven', {size = 32, maxWidth = width}) local even = font:layout('one two three four five six seven', {size = 32, maxWidth = width, balance = 'allLines'}) return tostring(widest(last) < widest(greedy)) .. ' ' .. tostring(widest(even) < widest(last)) .. ' ' .. even.lineCount"), "true true 2");
    EXPECT_EQ(lua("local rich = graphics2d.newRichText('one two', {balance = 'allLines'}) local before = rich.balance rich.balance = 'none' return before .. ' ' .. rich.balance"), "allLines none");
}

// Rich text drawn twice in one frame with options that lay it out apart keeps a layout for each.
TEST_F(TextTest, KeepsADrawnLayoutForEachWayOfLayingItOut) {
    haylen::text::TextPlugin& plugin = fixture.engine().getService<haylen::text::TextPlugin>();
    const haylen::text::RichTextOptions prose{.family = fixture.engine().getService<haylen::text::FontLibrary>().getDefaultFamily(), .maxWidth = 200.0F};
    haylen::text::RichTextOptions balanced = prose;
    balanced.balance = haylen::text::Balance::AllLines;
    haylen::text::RichTextOptions joined = prose;
    joined.ligatures = false;
    haylen::text::RichTextOptions code = prose;
    code.code = true;

    const haylen::text::RichText* first = &plugin.getDrawnText("office of the ffi", prose, {}, 0.0);
    EXPECT_NE(&plugin.getDrawnText("office of the ffi", balanced, {}, 0.0), first);
    EXPECT_NE(&plugin.getDrawnText("office of the ffi", joined, {}, 0.0), first);
    EXPECT_NE(&plugin.getDrawnText("office of the ffi", code, {}, 0.0), first);
}

TEST_F(TextTest, InspectsFontsAndBuildsFamilies) {
    EXPECT_EQ(lua("return tostring(font.distanceField) .. ' ' .. font.nativeSize .. ' ' .. font.pageCount .. ' ' .. tostring(font:hasGlyph('A')) .. ' ' .. tostring(font:hasGlyph(0xE000))"), "true 48.0 1 true false");
    EXPECT_EQ(lua("local glyph = font:glyph('A') return tostring(glyph.visible) .. ' ' .. tostring(glyph.advance > 0) .. ' ' .. glyph.page .. ' ' .. tostring(font:page(1).width >= 512)"), "true true 1 true");
    EXPECT_EQ(lua("local shaped = font:shape('AV', {size = 96}) return font:toDistance(4, 32) == 2 * font:toDistance(2, 32) and #shaped == 2 and shaped[2].cluster == 2 and shaped[1].advance <= font:glyph('A').advance * 2"), "true");
    EXPECT_EQ(lua("local ink = font:glyph('g').ink local space = font:glyph(' ').ink return tostring(ink.y < 0 and ink.y + ink.height > 0 and ink.width > 0) .. ' ' .. tostring(space:empty())"), "true true");
    EXPECT_NE(lua("font:glyph('AB')").find("expected one character or a code point"), std::string::npos);
    EXPECT_NE(lua("font:hasGlyph(-2147483648)").find("expected a code point from 0 to 0x10FFFF"), std::string::npos);
    EXPECT_NE(lua("font:glyph(0x110000)").find("expected a code point from 0 to 0x10FFFF"), std::string::npos);
    EXPECT_NE(lua("font:page(2)").find("page out of range"), std::string::npos);

    fixture.runLua("pixel = assets.font('fonts/pixel.fnt') grid = graphics.newGridFont(assets.texture('images/coin.png'), {characters = 'ABCDEFGH', cellWidth = 8, cellHeight = 8, spacing = {0, 0}})");
    EXPECT_EQ(lua("return tostring(pixel.distanceField) .. ' ' .. pixel.nativeSize .. ' ' .. pixel:shape('AB')[1].advance - pixel:glyph('A').advance .. ' ' .. pixel:lineHeight(16) .. ' ' .. tostring(grid:hasGlyph('H'))"), "false 8.0 -1.0 20.0 true");
    EXPECT_EQ(lua("local layout = pixel:layout('AB', {size = 8}) return #layout.quads .. ' ' .. layout.quads[2].position.x .. ' ' .. layout.quads[2].page"), "2 8.0 1");

    // A font without a capital H reaches its capitals as high as its ascent.
    EXPECT_EQ(lua("return pixel:capHeight(16) .. ' ' .. pixel:ascent(16)"), "16.0 16.0");
    EXPECT_EQ(lua("local loaded = assets.load('images/coin.png', 'gridFont', {characters = 'XY', cellWidth = 16, cellHeight = 16}) return tostring(loaded:hasGlyph('Y'))"), "true");
    EXPECT_EQ(lua("local data = assets.text('fonts/pixel.fnt') local made = graphics.newBitmapFont(data, {assets.texture('fonts/pixel.png')}) return made:measure('AB', {size = 8})"), "17.0");
    EXPECT_NE(lua("assets.font('images/coin.png')").find("expected a .ttf, .otf, .ttc or .fnt file"), std::string::npos);
    EXPECT_NE(lua("graphics.newBitmapFont('garbage', {})").find("\"info\" and \"common\""), std::string::npos);

    fixture.runLua("family = graphics.newFontFamily({regular = font, bold = pixel, fallbacks = {grid}})");
    EXPECT_EQ(lua("return tostring(family.regular == nil) .. ' ' .. tostring(family.italic == nil) .. ' ' .. #family.fallbacks .. ' ' .. tostring(family.bold.distanceField)"), "false true 1 false");
    EXPECT_EQ(lua("local face, bold, italic = family:select({bold = true, italic = true}) return tostring(face.distanceField) .. ' ' .. tostring(bold) .. ' ' .. tostring(italic)"), "false false true");
    EXPECT_EQ(lua("local face, bold = family:select({bold = true}) local regular, synthetic = family:select() return tostring(bold) .. ' ' .. tostring(synthetic) .. ' ' .. tostring(regular.distanceField)"), "false false true");
    EXPECT_EQ(lua("local face, bold = family:resolve(0xE000) return tostring(face == nil) .. ' ' .. tostring(bold)"), "false false");
    EXPECT_EQ(lua("local face, bold, italic = family:resolve('H', {italic = true}) return tostring(face.distanceField) .. ' ' .. tostring(italic)"), "true true");
    EXPECT_NE(lua("graphics.newFontFamily({bold = font})").find("A font family needs a regular face."), std::string::npos);
    EXPECT_NE(lua("graphics.newFontFamily({regular = font, heavy = font})").find("Unknown option \"heavy\""), std::string::npos);

    // A glyph index from shaping reads its glyph back, and a bitmap font numbers its glyphs by code point.
    EXPECT_EQ(lua("local shaped = font:shape('A') local glyph = font:glyphByIndex(shaped[1].index) return tostring(glyph.index == shaped[1].index and glyph.advance == font:glyph('A').advance) .. ' ' .. pixel:glyphByIndex(65).advance"), "true 9.0");
    EXPECT_NE(lua("font:glyphByIndex(1000000)").find("The font has no glyph with index 1000000."), std::string::npos);
    EXPECT_NE(lua("font:glyphByIndex(-1)").find("expected a glyph index"), std::string::npos);
}

// A font family file names the font of each face by its path, and those fonts load as the same assets that their files load as alone.
TEST_F(TextTest, LoadsFontFamiliesFromTheirFiles) {
    fixture.runLua("family = assets.load('fonts/ui.fontfamily')");
    EXPECT_EQ(lua("return tostring(family.regular == assets.font('fonts/hebrew.ttf')) .. ' ' .. tostring(family.bold.distanceField) .. ' ' .. tostring(family.italic == nil) .. ' ' .. #family.fallbacks .. ' ' .. tostring(family.fallbacks[1] == assets.font('fonts/emoji.ttf')) .. ' ' .. tostring(family.systemFonts)"), "true false true 1 true false");
    EXPECT_EQ(lua("return tostring(assets.load('fonts/plain.fontfamily').systemFonts) .. ' ' .. tostring(assets.load('fonts/ui.fontfamily') == family)"), "true true");

    EXPECT_NE(lua("assets.load('fonts/heavy.fontfamily')").find("Unknown key \"heavy\" in the font family \"fonts/heavy.fontfamily\"."), std::string::npos);
    EXPECT_NE(lua("assets.load('fonts/faceless.fontfamily')").find("The font family \"fonts/faceless.fontfamily\" lacks the key \"regular\"."), std::string::npos);
    EXPECT_NE(lua("assets.load('fonts/picture.fontfamily')").find("names \"images/coin.png\", which is no font."), std::string::npos);
    EXPECT_NE(lua("assets.load('fonts/hollow.fontfamily')").find("names a fallback without a path."), std::string::npos);
}

// A color glyph tells it draws in its own colors and hands its vector image to the glyph, the quads of a layout and the glyphs of rich text, and the image draws as a sprite of any size.
TEST_F(TextTest, InspectsColorGlyphs) {
    fixture.runLua("emoji = assets.font('fonts/emoji.ttf') family = graphics.newFontFamily({regular = font, fallbacks = {emoji}})");
    EXPECT_EQ(lua("return tostring(emoji:hasColorGlyph('\\u{1F600}')) .. ' ' .. tostring(emoji:hasColorGlyph('A')) .. ' ' .. tostring(font:hasColorGlyph('A')) .. ' ' .. tostring(font:glyph('A').image)"), "true false false nil");
    EXPECT_EQ(lua("local glyph = emoji:glyph('\\u{1F600}') local width, height = glyph.image.width, glyph.image.height return tostring(glyph.visible) .. ' ' .. tostring(width == glyph.source.width and height == glyph.source.height and width > 40)"), "true true");
    EXPECT_EQ(lua("local quads = family:layout('A\\u{1F680}', {size = 24}).quads return tostring(quads[1].image) .. ' ' .. tostring(quads[2].image == emoji:glyph('\\u{1F680}').image) .. ' ' .. tostring(quads[2].font == emoji)"), "nil true true");
    EXPECT_EQ(lua("local glyphs = graphics2d.newRichText('A\\u{1F680}', {family = family}):frame().glyphs return tostring(glyphs[1].image) .. ' ' .. tostring(glyphs[2].image ~= nil)"), "nil true");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawVector(emoji:glyph('\\u{1F525}').image, 10, 10, {width = 64, height = 64})"), "nil");
}

TEST_F(TextTest, RejectsFontOptionsAndLengthsOutOfRange) {
    EXPECT_NE(lua("assets.font('fonts/hebrew.ttf', {bakeSize = 0})").find("The bake size of a TrueType font must be positive and at most the maximum texture size of"), std::string::npos);
    EXPECT_NE(lua("assets.font('fonts/hebrew.ttf', {spread = 0})").find("The spread of a TrueType font must be positive"), std::string::npos);
    EXPECT_NE(lua("assets.font('fonts/hebrew.ttf', {atlasSize = 100000})").find("The atlas size of a TrueType font must be positive"), std::string::npos);
    EXPECT_NE(lua("graphics.newGridFont(assets.texture('images/coin.png'), {characters = 'A', cellWidth = 8, cellHeight = 8, margin = {20, 20}})").find("The grid font image holds 0 cells, fewer than its 1 characters."), std::string::npos);

    // A length that is not a number could never be found in the layout cache again.
    EXPECT_NE(lua("graphics2d.measureText(nil, 'x', {size = 0 / 0})").find("Text needs a finite size, maximum width, maximum height, minimum scale and line spacing."), std::string::npos);
    EXPECT_NE(lua("font:layout('x', {maxWidth = math.huge})").find("Text needs a finite size, maximum width, maximum height, minimum scale and line spacing."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x', {maxWidth = 0 / 0})").find("Rich text needs a finite maximum width."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x').maxWidth = math.huge").find("Rich text needs a finite maximum width."), std::string::npos);
}

TEST_F(TextTest, FitsTextInItsBox) {
    EXPECT_EQ(lua("local w = graphics2d.measureText(nil, 'Treasure of the deep', {size = 40}) local fw, fh = graphics2d.measureText(nil, 'Treasure of the deep', {size = 40, maxWidth = w / 2, minScale = 0.25, wrap = false}) return fw <= w / 2 and fw > w * 0.45"), "true");
    EXPECT_EQ(lua("local _, h = graphics2d.measureText(nil, string.rep('Coins and gems. ', 12), {size = 40, maxWidth = 300, maxHeight = 120, minScale = 0.25}) return h <= 120"), "true");
    EXPECT_EQ(lua("return font:layout('Treasure of the deep', {size = 40, maxWidth = 50, minScale = 0.5, wrap = false}).lineCount"), "1");
    EXPECT_NE(lua("graphics2d.measureText(nil, 'x', {minScale = 0})").find("The \"minScale\" of a text style is a share of its size above 0 and at most 1."), std::string::npos);
    EXPECT_NE(lua("graphics2d.measureText(nil, 'x', {minScale = 2})").find("The \"minScale\" of a text style is a share of its size above 0 and at most 1."), std::string::npos);
}

TEST_F(TextTest, EndsParagraphsAtEverySeparatorAndHidesControlCharacters) {
    EXPECT_EQ(lua(R"(local function lines(text) return font:layout(text, {size = 20}).lineCount end return lines('a\rb') .. ' ' .. lines('a\r\nb') .. ' ' .. lines('a\u{2029}b\u{85}c\u{1C}d') .. ' ' .. lines('a\u{2028}b') .. ' ' .. lines('a\vb'))"), "2 2 4 2 2");
    EXPECT_EQ(lua(R"(return graphics2d.newRichText('a\r\nb\rc\u{2029}d'):frame().lineCount .. ' ' .. graphics2d.newRichText('[center]\r\nx\r\n[/center]\r\ny'):frame().lineCount)"), "4 2");

    // A tab draws no missing glyph box and takes no room.
    EXPECT_EQ(lua(R"(local laid = font:layout('a\tb', {size = 20}) return #laid.quads .. ' ' .. tostring(math.abs(laid.size.x - font:measure('a', {size = 20}) - font:measure('b', {size = 20})) < 0.01))"), "2 true");
}

// The style option `lineHeight` and the rich text option and property of the same name give each line its own height or every line the height of the tallest, and they take only the names of those two ways.
TEST_F(TextTest, GivesLinesTheirOwnHeightOrTheTallest) {
    EXPECT_EQ(lua("local natural = graphics2d.newRichText('a\\n[size=64]B[/size]\\nc', {size = 20}) local uniform = graphics2d.newRichText('a\\n[size=64]B[/size]\\nc', {size = 20, lineHeight = 'uniform'}) local _, naturalHeight = natural:size() local _, uniformHeight = uniform:size() local before = natural.lineHeight natural.lineHeight = 'uniform' local _, changedHeight = natural:size() return tostring(uniformHeight > naturalHeight) .. ' ' .. before .. ' ' .. uniform.lineHeight .. ' ' .. tostring(changedHeight == uniformHeight)"), "true natural uniform true");
    EXPECT_EQ(lua("local _, natural = graphics2d.measureText(nil, 'a\\nb', {size = 20}) local _, uniform = graphics2d.measureText(nil, 'a\\nb', {size = 20, lineHeight = 'uniform'}) return tostring(natural == uniform)"), "true");
    EXPECT_NE(lua("font:layout('x', {lineHeight = 'tall'})").find("unknown value 'tall'"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x', {lineHeight = 'tall'})").find("unknown value 'tall'"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x').lineHeight = 'tall'").find("unknown value 'tall'"), std::string::npos);
}

// The anchor is the fraction of the block that lands on the position, and the line spacing spreads the lines apart.
TEST_F(TextTest, PlacesTheBlockByItsAnchorAndSpacesItsLines) {
    EXPECT_EQ(lua("local plain = font:layout('AB', {size = 20}) local moved = font:layout('AB', {size = 20, anchor = {0.5, 1}}).quads[1].position local quad = plain.quads[1].position return tostring(math.abs(moved.x - quad.x + plain.size.x * 0.5) < 0.001 and math.abs(moved.y - quad.y + plain.size.y) < 0.001)"), "true");
    EXPECT_EQ(lua("return font:layout('A\\nB', {size = 20, lineSpacing = 2}).size.y > font:layout('A\\nB', {size = 20}).size.y"), "true");
}

TEST_F(TextTest, SameFontsCompareEqual) {
    fixture.runLua("pixel = assets.font('fonts/pixel.fnt') family = graphics.newFontFamily({regular = font, fallbacks = {pixel}}) target = graphics.newRenderTarget(8, 8)");
    EXPECT_EQ(lua("return tostring(family.fallbacks[1] == family.fallbacks[1]) .. ' ' .. tostring(family:resolve('A') == family.regular) .. ' ' .. tostring(family.regular == font) .. ' ' .. tostring(pixel == assets.font('fonts/pixel.fnt'))"), "true true true true");
    EXPECT_EQ(lua("return tostring(pixel == font) .. ' ' .. tostring(family == graphics.newFontFamily({regular = font})) .. ' ' .. tostring(target == graphics.newRenderTarget(8, 8))"), "false false false");

    // Values of different types are never equal, and comparing them raises no error.
    EXPECT_EQ(lua("return tostring(font == family) .. ' ' .. tostring(target == target.texture) .. ' ' .. tostring(graphics.whiteTexture() == font)"), "false false false");
}

// Markup drawn and measured the same way every frame lays out once, so those frames allocate no more than frames without it, while its effects follow the time the app has run and markup that changes lays out anew.
TEST_F(TextTest, KeepsTheLayoutOfRichTextDrawnEveryFrame) {
    // clang-format off
    const auto measure = [this](const std::string& body) {
        fixture.runLua("require('haylen.scene').clear() require('haylen.scene').push({render = function() graphics2d.beginScreen() " + body + " end})");
        fixture.frames(5);
        const test::AllocationTracker tracker;
        fixture.frames(10);
        return tracker.getTotal();
    };
    // clang-format on
    const std::size_t empty = measure("");
    EXPECT_EQ(measure("graphics2d.drawRichText('[wave]Moving[/wave] [b]bold[/b] text', 10, 20, {size = 24, maxWidth = 400}) graphics2d.measureRichText('[b]Score[/b]', {size = 24})"), empty);

    // Color emoji draw the rasters their atlas keeps, so they allocate nothing either once they have drawn.
    fixture.runLua("emoji = graphics.newFontFamily({regular = font, fallbacks = {assets.font('fonts/emoji.ttf')}})");
    EXPECT_EQ(measure("graphics2d.drawRichText('[wave]Party[/wave] \\u{1F389} [b]\\u{1F525}[/b]', 10, 20, {family = emoji, size = 24}) graphics2d.drawText(emoji, 'Ship \\u{1F680}\\u{2B50}', 10, 80, {size = 32, shadowOffset = {2, 2}, shadowColor = '#80000000'})"), empty);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_GT(lua("return graphics2d.stats().sprites"), "0");

    // A font given where a family goes stands for the same family every frame.
    EXPECT_EQ(measure("graphics2d.drawRichText('[b]Plain[/b] font', 10, 20, {family = font, size = 24})"), empty);

    // The families of the fonts of the options compare by name and family every frame.
    EXPECT_EQ(measure("graphics2d.drawRichText('[font=title]Gold[/font] and [font=pixel]coins[/font]', 10, 20, {size = 24, fonts = {title = font, pixel = font}})"), empty);

    // Markup that changes every frame still draws, as a new layout each time.
    EXPECT_GT(measure("frameCount = (frameCount or 0) + 1 graphics2d.drawRichText('Frame ' .. frameCount, 10, 20)"), empty);
    EXPECT_EQ(lua("return tostring(graphics2d.measureRichText('[b]Score[/b]', {size = 24}) > 0)"), "true");
}

TEST_F(TextTest, MakesDrawsAndMeasuresRichText) {
    fixture.runLua("text = graphics2d.newRichText('[b]Hi[/b] [url=next]there[/url] [hint=Tip]you[/hint]', {size = 24, maxWidth = 300, align = 'center', color = '#FFFFFF'})");
    EXPECT_EQ(lua("local w, h = text:size() return w .. ' ' .. tostring(h > 20) .. ' ' .. text.characterCount .. ' ' .. text.markup"), "300.0 true 12 [b]Hi[/b] [url=next]there[/url] [hint=Tip]you[/hint]");
    EXPECT_EQ(lua("local layout = text:frame() local link = layout.links[1].rect return text:linkAt(link.x + 2, link.y + 2) .. ' ' .. tostring(text:linkAt(0, 0)) .. ' ' .. text:hintAt(layout.hints[1].rect.x + 1, layout.hints[1].rect.y + 1)"), "next nil Tip");
    EXPECT_EQ(lua("local layout = text:frame() return #layout.glyphs .. ' ' .. layout.lineCount .. ' ' .. layout.glyphs[1].char .. ' ' .. tostring(layout.glyphs[1].syntheticBold) .. ' ' .. layout.boxes[1].kind .. ' ' .. layout.links[1].link"), "10 1 H true underline next");

    fixture.runLua("text.maxWidth = 40 text.scale = 2");
    EXPECT_EQ(lua("local w, h = text:size() return w .. ' ' .. tostring(h > 100) .. ' ' .. text.maxWidth .. ' ' .. text.scale"), "40.0 true 40.0 2.0");
    fixture.runLua("text.markup = 'abc'");
    EXPECT_EQ(lua("return text.characterCount .. ' ' .. text.visibleCharacters .. ' ' .. tostring(text.revealing)"), "3 3 false");
    fixture.runLua("text.visibleCharacters = 1");
    EXPECT_EQ(lua("return text.visibleCharacters .. ' ' .. tostring(text.revealing) .. ' ' .. tostring(text:frame().glyphs[2].visible)"), "1 true false");
    fixture.runLua("text.visibleRatio = 1 text.visibleCharacters = -1");
    EXPECT_EQ(lua("return text.visibleCharacters .. ' ' .. text.visibleRatio"), "3 1.0");

    // The bold and italic options style all the text as `[b]` and `[i]` would, here synthesized from the default font.
    EXPECT_EQ(lua("local glyph = graphics2d.newRichText('ab', {bold = true, italic = true}):frame().glyphs[2] return tostring(glyph.syntheticBold) .. ' ' .. tostring(glyph.syntheticItalic)"), "true true");

    fixture.runLua("typed = graphics2d.newRichText('abcd', {revealSpeed = 20})");
    EXPECT_EQ(lua("typed:update(0.11) return typed.visibleCharacters .. ' ' .. string.format('%.2f', typed.time)"), "2 0.11");

    // Time that goes back or is not finite, and a ratio that is not a number, leave the text where it was.
    for (const char* call : {"typed:update(-1)", "typed:update(0 / 0)", "typed:update(1 / 0)"}) {
        EXPECT_NE(lua(call).find("Rich text moves forward by a number of seconds that is finite and not negative."), std::string::npos) << call;
    }

    EXPECT_NE(lua("typed.visibleRatio = 0 / 0").find("The visible ratio of rich text must be a number."), std::string::npos);
    EXPECT_EQ(lua("return typed.visibleCharacters .. ' ' .. string.format('%.2f', typed.time)"), "2 0.11");

    EXPECT_EQ(render("graphics2d.beginScreen() text:draw(10, 20, {layer = 1}) graphics2d.drawRichText('[wave]hello[/wave] [img=images/coin.png]', 10, 60, {size = 20, layer = 2})"), "nil");
    EXPECT_EQ(lua("return graphics2d.stats().sprites"), "9");
    EXPECT_EQ(lua("local w, h = graphics2d.measureRichText('[size=40]big[/size]', {family = font}) local small = graphics2d.measureRichText('big') return tostring(w > small) .. ' ' .. tostring(h >= 40)"), "true true");

    EXPECT_NE(lua("graphics2d.newRichText('[b]open')").find("The tag \"[b]\" is never closed."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x', {sizes = 3})").find("Unknown option \"sizes\""), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x', {family = 3})").find("expected a FontFamily or a Font"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('x', {fonts = {graphics.newFontFamily({regular = font})}})").find("The \"fonts\" option maps font names to families, so its keys must be strings."), std::string::npos);
    EXPECT_NE(render("graphics2d.drawRichText('x', 0, 0)").find("No canvas is active"), std::string::npos);
}

// Rich text drawn every frame lays out again each time, and the images of its `[img]` tags load once while frames keep drawing them.
TEST_F(TextTest, KeepsTheImagesOfRichTextThatFramesKeepDrawing) {
    std::vector<std::string> log;
    // clang-format off
    const auto record = [&log](std::string kind) {
        return [&log, kind](const auto& asset, haylen::core::EventBus::Event&) {
            log.push_back(kind + " " + asset.path);
        };
    };
    // clang-format on
    const haylen::core::Connection loaded = fixture.engine().getEvents().on<haylen::assets::Manager::AssetLoaded>(record("loaded"));
    const haylen::core::Connection unloaded = fixture.engine().getEvents().on<haylen::assets::Manager::AssetUnloaded>(record("unloaded"));

    fixture.runLua("drawn = true require('haylen.scene').push({render = function() graphics2d.beginScreen() if drawn then graphics2d.drawRichText('Coins [img=images/coin.png]', 0, 0, {tint = '#FF8080'}) end end})");
    fixture.frames(5);
    EXPECT_EQ(log, (std::vector<std::string>{"loaded images/coin.png"}));
    EXPECT_EQ(lua("local w = graphics2d.measureRichText('[img=images/coin.png]', {tint = '#FFFFFF'}) return w"), "32.0");

    fixture.runLua("drawn = false");
    fixture.frames(3);
    EXPECT_EQ(log, (std::vector<std::string>{"loaded images/coin.png", "unloaded images/coin.png"}));
}

// The image of an `[img]` tag is the texture asset of its file, so a file that changes in development shows its new pixels in the rich text that holds it.
TEST_F(TextTest, ShowsTheNewPixelsOfAnImageWhoseFileChanges) {
    fixture.runLua("label = graphics2d.newRichText('Coins [img=images/coin.png]') label:size()");
    lua_State* L = fixture.lua();
    lua_getglobal(L, "label");
    haylen::text::RichText& label = Userdata::check<haylen::text::RichText>(L, -1);
    lua_pop(L, 1);
    ASSERT_EQ(label.getLayout().images.size(), 1U);
    const haylen::graphics::Texture shown = label.getLayout().images[0].texture;
    EXPECT_EQ(shown.getSize().x, 32.0F);

    fixture.package().setFile("content/images/coin.png", test::TestFiles::pngImage(48, 16, 0xFF0000FFU));
    EXPECT_EQ(fixture.engine().getAssets().reload("images/coin.png").inPlace, 1U);
    EXPECT_EQ(label.getLayout().images[0].texture, shown);
    EXPECT_EQ(shown.getSize().x, 48.0F);
}

// Rich text objects and immediate rich text draw with a tint, and objects also with a scale from the top-left corner.
TEST_F(TextTest, TintsAndScalesDrawnRichText) {
    fixture.runLua("label = graphics2d.newRichText('[b]Gold[/b]', {size = 20})");
    EXPECT_EQ(render("graphics2d.beginScreen() label:draw(0, 0, {scale = {2, 3}, tint = '#80FFFFFF', layer = 1}) graphics2d.drawRichText('Gold', 0, 40, {tint = '#FF0000', layer = 2})"), "nil");
    EXPECT_NE(render("graphics2d.beginScreen() label:draw(0, 0, {scale = 'big'})").find("The option \"scale\" of \"draw\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() label:draw(0, 0, {tints = '#FFFFFF'})").find("Unknown option \"tints\""), std::string::npos);
    EXPECT_NE(render("graphics2d.beginScreen() graphics2d.drawRichText('Gold', 0, 0, {tint = 5})").find("The option \"tint\" of \"drawRichText\""), std::string::npos);
}

TEST_F(TextTest, ChangesRichTextOptionsAsProperties) {
    fixture.runLua("story = graphics2d.newRichText('ab', {revealSpeed = 10}) story:update(0.15)");

    // The markup and the options that the text has already change nothing, so an app that writes them in every frame never holds the reveal at its start.
    EXPECT_EQ(lua("story.markup = 'ab' story.color = story.color story.bold = story.bold story.family = story.family story.revealSpeed = 10 return story.visibleCharacters"), "1");

    fixture.runLua("story.color = '#FFFF0000' story.bold = true story.italic = true story.align = 'center' story.direction = 'rightToLeft' story.language = 'he' story.lineSpacing = 2 story.underlineLinks = false");
    EXPECT_EQ(lua("return story.color:toHex() .. ' ' .. tostring(story.bold) .. ' ' .. tostring(story.italic) .. ' ' .. story.align .. ' ' .. story.direction .. ' ' .. story.language .. ' ' .. story.lineSpacing .. ' ' .. tostring(story.underlineLinks) .. ' ' .. story.revealSpeed"), "#FFFF0000 true true center rightToLeft he 2.0 false 10.0");

    // Changing an option lays the text out again and leaves its reveal where it stands.
    EXPECT_EQ(lua("local glyph = story:frame().glyphs[1] return story.visibleCharacters .. ' ' .. tostring(glyph.syntheticBold) .. ' ' .. glyph.color:toHex()"), "1 true #FFFF0000");
    EXPECT_EQ(lua("story.revealSpeed = 0 story.family = assets.font('fonts/pixel.fnt') return story.visibleCharacters .. ' ' .. tostring(story.family.regular == assets.font('fonts/pixel.fnt'))"), "2 true");
    EXPECT_NE(lua("story.lineSpacing = 0").find("Rich text needs a positive size, scale and line spacing."), std::string::npos);

    // The size at another width measures the text without changing its own width.
    EXPECT_EQ(lua("local wide = graphics2d.newRichText('one two three') local width = wide:size(40) return width .. ' ' .. tostring(wide:size() > 40) .. ' ' .. wide.maxWidth"), "40.0 true 0.0");
}

TEST_F(TextTest, ShapesAndOrdersRightToLeftText) {
    fixture.runLua("hebrew = assets.font('fonts/hebrew.ttf') scripts = graphics.newFontFamily({regular = font, fallbacks = {hebrew}})");

    // Left-to-right text puts the Hebrew word after it reversed, drawn by the fallback, and the first Hebrew letter stands last on the right.
    EXPECT_EQ(lua("local laid = scripts:layout('abc שלום', {size = 20}) local last = laid.quads[#laid.quads] return #laid.quads .. ' ' .. tostring(laid.quads[1].font == font) .. ' ' .. tostring(last.font == hebrew) .. ' ' .. laid.lineCount"), "7 true true 1");
    EXPECT_EQ(lua("local w, h = scripts:measure('שלום', {size = 20}) local laid = scripts:layout('שלום', {size = 20}) return tostring(w == laid.size.x and h == laid.size.y)"), "true");
    EXPECT_EQ(lua("local w = graphics2d.measureText(scripts, 'שלום abc', {size = 20, maxWidth = 50, direction = 'rightToLeft', language = 'he'}) return w"), "50.0");
    EXPECT_EQ(lua("local shaped = hebrew:shape('שלום', {direction = 'rightToLeft', size = 40}) return #shaped .. ' ' .. shaped[1].cluster .. ' ' .. shaped[4].cluster .. ' ' .. tostring(shaped[1].advance > 0)"), "4 4 1 true");
    EXPECT_EQ(lua("return hebrew:glyph('ש').index .. ' ' .. tostring(hebrew:glyph('ש').visible)"), lua("return hebrew:shape('ש')[1].index .. ' true'"));

    // Rich text reads a paragraph right to left when asked or from its first letter, and markup sets the direction of a paragraph.
    EXPECT_EQ(lua("local laid = graphics2d.newRichText('שלום abc', {family = scripts, direction = 'rightToLeft', language = 'he'}):frame() return tostring(laid.lines[1].rightToLeft) .. ' ' .. tostring(laid.characters[1].rightToLeft) .. ' ' .. tostring(laid.characters[6].rightToLeft) .. ' ' .. laid.characters[6].first .. '-' .. laid.characters[6].last"), "true true false 6-6");
    EXPECT_EQ(lua("local laid = graphics2d.newRichText('abc\\n[p dir=rightToLeft align=start]abc[/p]', {family = scripts, maxWidth = 200}):frame() return tostring(laid.lines[1].rightToLeft) .. ' ' .. tostring(laid.lines[2].rightToLeft) .. ' ' .. tostring(laid.lines[2].rect.x > 100)"), "false true true");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(scripts, 'שלום abc', 10, 10, {size = 24, direction = 'auto', language = 'he', bold = true, italic = true, align = 'end', maxWidth = 300})"), "nil");
    EXPECT_NE(lua("graphics2d.measureText(nil, 'x', {direction = 'up'})").find("direction"), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('[p dir=up]x[/p]')").find("The \"dir\" of \"[p]\" must be \"auto\", \"leftToRight\" or \"rightToLeft\"."), std::string::npos);
}

TEST_F(TextTest, RegistersEffectsIconsAndFonts) {
    fixture.runLua("graphics2d.addTextEffect('lift', function(run, attributes) for glyph = 1, run.count do run.offsetY[glyph] = run.offsetY[glyph] - attributes.by * run.index[glyph] run.visible[glyph] = run.codePoint[glyph] ~= utf8.codepoint('x') and 1 or 0 run.red[glyph], run.green[glyph], run.blue[glyph], run.alpha[glyph] = 1, 0, 0, 1 end end)");
    fixture.runLua("lifted = graphics2d.newRichText('[lift by=3]axb[/lift]c')");
    EXPECT_EQ(lua("local moved, still = lifted:frame(), graphics2d.newRichText('axbc'):frame() return string.format('%.1f %.1f', still.glyphs[1].rect.y - moved.glyphs[1].rect.y, still.glyphs[3].rect.y - moved.glyphs[3].rect.y) .. ' ' .. tostring(moved.glyphs[2].visible) .. ' ' .. moved.glyphs[1].color:toHex() .. ' ' .. tostring(still.glyphs[4].rect.y == moved.glyphs[4].rect.y)"), "3.0 9.0 false #FFFF0000 true");
    EXPECT_NE(lua("local names = table.concat(graphics2d.textEffectNames(), ',') return names").find("lift"), std::string::npos);
    EXPECT_NE(lua("graphics2d.addTextEffect('wave', function() end)").find("The name \"wave\" belongs to a built-in text effect, so no other effect can take it."), std::string::npos);
    EXPECT_NE(lua("graphics2d.newRichText('[unknown]x[/unknown]')").find("The markup \"[unknown]\" is neither a tag nor a registered text effect."), std::string::npos);

    fixture.runLua("graphics2d.addTextEffect('broken', function(run) error('effect failed') end)");
    EXPECT_NE(lua("graphics2d.newRichText('[broken]x[/broken]'):frame()").find("effect failed"), std::string::npos);

    // An effect cannot change the text it runs on, and the text works again once the effect is gone.
    fixture.runLua("graphics2d.addTextEffect('rewrite', function(run) story.markup = 'other' end) story = graphics2d.newRichText('[rewrite]ab[/rewrite]')");
    EXPECT_NE(lua("story:frame()").find("A text effect cannot change or lay out the rich text it runs on."), std::string::npos);
    EXPECT_EQ(lua("story.markup = 'plain' return #story:frame().glyphs"), "5");

    // The index of a glyph counts every character inside the tag, spaces and icons included, from the one the tag starts with.
    fixture.runLua("indices = {} graphics2d.addTextEffect('probe', function(run) for glyph = 1, run.count do indices[#indices + 1] = math.tointeger(run.index[glyph]) end end) graphics2d.addTextIcon('dot', assets.texture('images/coin.png'))");
    EXPECT_EQ(lua("graphics2d.newRichText('x[probe] a[icon=dot]b[/probe]'):frame() return table.concat(indices, ',')"), "2,4");

    // A new family may cluster the text differently, so the characters the tags start at are found again.
    fixture.runLua(R"(indices = {} probed = graphics2d.newRichText('e\u{301}[probe]x[/probe]') probed:frame())");
    fixture.runLua("probed.family = graphics.newGridFont(assets.texture('images/coin.png'), {characters = 'ex', cellWidth = 8, cellHeight = 8}) probed:frame()");
    EXPECT_EQ(lua("return table.concat(indices, ',') .. ' ' .. probed.characterCount"), "1,1 3");

    fixture.runLua("graphics2d.addTextIcon('coin', assets.texture('images/coin.png'), {source = {0, 0, 16, 16}, width = 20, height = 20})");
    EXPECT_EQ(lua("local layout = graphics2d.newRichText('pay [icon=coin] [icon=coin height=10]'):frame() return layout.images[1].rect.width .. ' ' .. layout.images[2].rect.width"), "20.0 10.0");
    EXPECT_NE(lua("graphics2d.addTextIcon('bad', nil)").find("error"), std::string::npos);

    // An icon ends with its owner or its connection, and text laid out before measures again.
    fixture.runLua("paying = graphics2d.newRichText('[icon=coin]') cover = {} graphics2d.addTextIcon('coin', assets.texture('images/coin.png'), {width = 30, height = 20, owner = cover})");
    EXPECT_EQ(lua("return (paying:size())"), "30.0");
    fixture.runLua("cover = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(lua("return (paying:size())"), "20.0");
    EXPECT_NE(lua("graphics2d.addTextIcon('gem', assets.texture('images/coin.png')):disconnect() graphics2d.newRichText('[icon=gem]'):frame()").find("Add the icon with \"graphics2d.addTextIcon\"."), std::string::npos);

    fixture.runLua("family = graphics.newFontFamily({regular = font})");
    EXPECT_EQ(lua("local story = graphics2d.newRichText('[font=serif]x[/font]', {fonts = {serif = family}}) return story.characterCount"), "1");
}

// A Lua effect runs once for each tag and frame over float buffers of the glyphs of its tag, so a frame of a Lua effect allocates nothing once its buffers fit, and a table of keys plays without Lua.
TEST_F(TextTest, RunsTextEffectsOverBuffersAndKeys) {
    fixture.runLua("calls = 0 graphics2d.addTextEffect('sway', function(run, attributes) calls = calls + 1 for glyph = 1, run.count do run.offsetX[glyph] = run.offsetX[glyph] + math.sin(run.time + run.index[glyph]) * attributes.by run.alpha[glyph] = 0.5 end end)");
    fixture.runLua("swaying = graphics2d.newRichText('[sway by=4]steady[/sway] [sway by=2 tone=low]text[/sway]') swaying:update(0.1) swaying:frame()");
    EXPECT_EQ(lua("return calls"), "2");
    EXPECT_EQ(lua("local frame = swaying:frame() return string.format('%.1f', frame.glyphs[1].color.a)"), "0.5");

    lua_State* L = fixture.lua();
    lua_getglobal(L, "swaying");
    haylen::text::RichText& swaying = Userdata::check<haylen::text::RichText>(L, -1);
    lua_pop(L, 1);
    swaying.update(1.0F / 60.0F);
    static_cast<void>(swaying.getFrame());
    {
        const test::AllocationTracker allocations;
        for (int frame = 0; frame < 3; ++frame) {
            swaying.update(1.0F / 60.0F);
            static_cast<void>(swaying.getFrame());
        }

        EXPECT_EQ(allocations.getTotal(), 0U);
    }

    fixture.runLua("graphics2d.addTextEffect('hop', {stagger = 0.5, loop = false, keys = {{time = 0}, {time = 1, offsetY = -10, color = '#80FFFFFF', easing = 'linear'}}})");
    EXPECT_EQ(lua("local hopping, still = graphics2d.newRichText('[hop]ab[/hop]'), graphics2d.newRichText('ab') hopping:update(0.5) local moved, plain = hopping:frame(), still:frame() return string.format('%.1f %.1f', moved.glyphs[1].rect.y - plain.glyphs[1].rect.y, moved.glyphs[2].rect.y - plain.glyphs[2].rect.y)"), "-5.0 0.0");
    EXPECT_NE(lua("graphics2d.addTextEffect('late', {keys = {{time = 1}, {time = 0}}})").find("The keys of a keyframe text effect need times of zero or more seconds, in order."), std::string::npos);
    EXPECT_NE(lua("graphics2d.addTextEffect('odd', {keys = {{time = 0, scale = 2}}})").find("Unknown option \"scale\"."), std::string::npos);
    EXPECT_NE(lua("graphics2d.addTextEffect('none', 3)").find("function or table expected"), std::string::npos);
}

// The font library names families for every lookup by name, the family added last answers, and a family ends with its owner or its connection.
TEST_F(TextTest, NamesFamiliesInTheFontLibrary) {
    fixture.runLua("hebrew = assets.font('fonts/hebrew.ttf') owner = {} story = graphics.newFontFamily({regular = hebrew}) connection = graphics.addFontFamily('story', story, {owner = owner})");
    EXPECT_EQ(lua("return tostring(graphics.fontFamily('story') == story) .. ' ' .. table.concat(graphics.fontFamilyNames(), ',')"), "true default,monospace,story");
    EXPECT_EQ(lua("return tostring(graphics.fontFamily('default').regular == font) .. ' ' .. tostring(graphics.fontFamily('monospace').regular == graphics.fontFamily('default').mono) .. ' ' .. tostring(graphics.fontFamily('title'))"), "true true nil");
    EXPECT_EQ(lua("local rich = graphics2d.newRichText('[font=story]x[/font][font=monospace]y[/font]') rich:frame() return rich.characterCount"), "2");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawRichText('[font=story]x[/font]', 0, 0)"), "nil");

    fixture.runLua("later = {} graphics.addFontFamily('story', hebrew, {owner = later})");
    EXPECT_EQ(lua("return tostring(graphics.fontFamily('story').regular == hebrew) .. ' ' .. tostring(graphics.fontFamily('story') == story)"), "true false");
    fixture.runLua("later = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(lua("return tostring(graphics.fontFamily('story') == story)"), "true");
    fixture.runLua("connection:disconnect()");
    EXPECT_EQ(lua("return tostring(graphics.fontFamily('story'))"), "nil");
    EXPECT_NE(lua("graphics2d.newRichText('[font=story]x[/font]'):frame()").find("Add the family with \"graphics.addFontFamily\""), std::string::npos);
    EXPECT_EQ(lua("cover = {} graphics.addFontFamily('default', hebrew, {owner = cover}) return tostring(graphics2d.defaultFont() == hebrew) .. ' ' .. tostring(graphics.fontFamily('engine').regular == hebrew)"), "true false");
    fixture.runLua("cover = nil collectgarbage() collectgarbage()");
    EXPECT_EQ(lua("return tostring(graphics2d.defaultFont() == font)"), "true");
    EXPECT_NE(lua("graphics.addFontFamily('engine', story)").find("\"engine\""), std::string::npos);
    EXPECT_NE(lua("graphics.addFontFamily('', story)").find("A font family needs a name."), std::string::npos);
    EXPECT_NE(lua("graphics.addFontFamily('story', story, {owned = owner})").find("Unknown option \"owned\"."), std::string::npos);
}

// A text laid out with `haylen.text` measures as the font measures it, knows the width of its widest word, keeps its font or family alive while Lua holds it, and draws every frame without shaping it again.
TEST_F(TextTest, LaysTextOutOnce) {
    fixture.runLua("text = require('haylen.text')");
    EXPECT_EQ(lua("local laid = text.layout(font, 'Hi\\nyou', {size = 20}) local w, h = font:measure('Hi\\nyou', {size = 20}) return tostring(laid.width == w and laid.height == h and laid.size.x == w) .. ' ' .. laid.lineCount .. ' ' .. laid.characterCount .. ' ' .. tostring(laid.waitingForFonts)"), "true 2 5 false");
    EXPECT_EQ(lua("return text.layout(nil, 'Same', {size = 20}).width == text.layout(font, 'Same', {size = 20}).width"), "true");
    EXPECT_EQ(lua("local laid = text.layout(font, 'Hi you', {size = 20, maxWidth = 5}) return tostring(laid.minimumWidth == text.layout(font, 'you', {size = 20}).minimumWidth) .. ' ' .. tostring(laid.minimumWidth > laid.width and laid.minimumWidth < text.layout(font, 'Hi you', {size = 20}).width)"), "true true");
    EXPECT_EQ(lua("laid = text.layout(graphics.newFontFamily({regular = assets.font('fonts/hebrew.ttf')}), 'שלום', {size = 24}) collectgarbage() collectgarbage() return laid.width > 0"), "true");
    EXPECT_EQ(render("graphics2d.beginScreen() graphics2d.drawText(laid, 10, 10, {color = '#FF00FF00'})"), "nil");
    EXPECT_NE(lua("text.layout('font', 'x')").find("haylen.Font expected"), std::string::npos);
    EXPECT_NE(lua("text.layout(font, 'x', {layer = 1})").find("Unknown option \"layer\""), std::string::npos);
}

} // namespace haylen::lua::text
