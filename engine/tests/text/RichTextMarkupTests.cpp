#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/text/Gradient.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/RichTextDocument.hpp"
#include "haylen/text/Style.hpp"

namespace haylen::text {

class RichTextMarkupTest : public ::testing::Test {
  protected:
    using Kind = RichTextDocument::Inline::Kind;

    [[nodiscard]] static std::string errorOf(const std::string& markup) {
        try {
            static_cast<void>(RichText::parse(markup));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return "no error";
    }
};

// Paragraph markup reads the alignment and direction names that Lua and GUIs use, from the one table the text style keeps.
TEST_F(RichTextMarkupTest, ReadsTheAlignmentAndDirectionNamesOfTheTextStyle) {
    for (const auto& [name, alignment] : core::EnumNames<Alignment>::kNames) {
        EXPECT_EQ(RichText::parse("[p align=" + std::string(name) + "]x[/p]").paragraphs[0].align, alignment);
        EXPECT_EQ(core::EnumNames<text::Alignment>::name(alignment), name);
    }

    for (const auto& [name, direction] : core::EnumNames<Direction>::kNames) {
        EXPECT_EQ(RichText::parse("[p dir=" + std::string(name) + "]x[/p]").paragraphs[0].direction, direction);
        EXPECT_EQ(core::EnumNames<text::Direction>::name(direction), name);
    }

    EXPECT_FALSE(core::EnumNames<text::Alignment>::fromName("justify").has_value());
    EXPECT_FALSE(core::EnumNames<text::Direction>::fromName("up").has_value());
    EXPECT_NE(errorOf("[p dir=up]x[/p]").find("The \"dir\" of \"[p]\" must be \"auto\", \"leftToRight\" or \"rightToLeft\"."), std::string::npos);
    std::string nested;
    for (int depth = 0; depth < 300; ++depth) {
        nested += "[wave]";
    }

    EXPECT_NE(errorOf(nested).find("Rich text nests at most 256 tags inside each other."), std::string::npos);
    EXPECT_EQ(errorOf("[ul bullet=\"a\nb\"]x[/ul]"), "Rich text markup at line 1, column 1: The \"bullet\" of \"[ul]\" is one line of at most 64 characters.");
}

TEST_F(RichTextMarkupTest, NestsInlineStylesAndMergesRuns) {
    const RichTextDocument document = RichText::parse("plain [b]bold [i]both[/i][/b] [color=#FF0000][u]red[/u][/color] [size=150%][s]big[/s][/size]");
    ASSERT_EQ(document.paragraphs.size(), 1U);
    const auto& inlines = document.paragraphs[0].inlines;
    ASSERT_EQ(inlines.size(), 7U);
    EXPECT_EQ(inlines[0].text, U"plain ");
    EXPECT_FALSE(document.styles[inlines[0].style].bold);
    EXPECT_TRUE(document.styles[inlines[1].style].bold);
    EXPECT_FALSE(document.styles[inlines[1].style].italic);
    EXPECT_TRUE(document.styles[inlines[2].style].bold);
    EXPECT_TRUE(document.styles[inlines[2].style].italic);

    const RichTextDocument::Style& red = document.styles[inlines[4].style];
    EXPECT_EQ(inlines[4].text, U"red");
    EXPECT_TRUE(red.underline);
    EXPECT_EQ(red.color, math::Color::fromHex(0xFF0000FFU));
    EXPECT_FLOAT_EQ(document.styles[inlines[6].style].sizeFactor, 1.5F);
    EXPECT_TRUE(document.styles[inlines[6].style].strike);

    // Closing a tag returns to the very style before it, so equal neighbors share one run.
    const RichTextDocument merged = RichText::parse("a[b][/b]b");
    ASSERT_EQ(merged.paragraphs[0].inlines.size(), 1U);
    EXPECT_EQ(merged.paragraphs[0].inlines[0].text, U"ab");
}

TEST_F(RichTextMarkupTest, ReadsStylesWithAttributes) {
    const RichTextDocument document = RichText::parse("[outline=3 color=blue][shadow=2,4 color=#80000000 blur=3][glow=5 color=gold][alpha=0.5][alpha=0.5][font=title][size=20][code][bgcolor=yellow]x[/bgcolor][/code][/size][/font][/alpha][/alpha][/glow][/shadow][/outline]");
    const RichTextDocument::Style& style = document.styles[document.paragraphs[0].inlines[0].style];
    EXPECT_FLOAT_EQ(style.outlineWidth, 3.0F);
    EXPECT_EQ(style.outlineColor, math::Color::fromHex(0x0000FFFFU));
    ASSERT_TRUE(style.shadow);
    EXPECT_EQ(style.shadow->offset, math::Vec2(2.0F, 4.0F));
    EXPECT_FLOAT_EQ(style.shadow->blur, 3.0F);
    EXPECT_NEAR(style.shadow->color.a, 0.5F, 0.01F);
    ASSERT_TRUE(style.glow);
    EXPECT_FLOAT_EQ(style.glow->width, 5.0F);
    EXPECT_FLOAT_EQ(style.alpha, 0.25F);
    EXPECT_EQ(style.font, "title");
    EXPECT_EQ(style.size, 20.0F);
    EXPECT_TRUE(style.mono);
    EXPECT_EQ(style.background, math::Color::fromHex(0xFFFF00FFU));
}

TEST_F(RichTextMarkupTest, EscapesBracketsAndSplitsParagraphs) {
    const RichTextDocument document = RichText::parse("[lb]b[rb] is not bold]\nsecond[br]line\n");
    ASSERT_EQ(document.paragraphs.size(), 3U);
    EXPECT_EQ(document.paragraphs[0].inlines[0].text, U"[b] is not bold]");
    ASSERT_EQ(document.paragraphs[1].inlines.size(), 3U);
    EXPECT_EQ(document.paragraphs[1].inlines[1].kind, Kind::LineBreak);
    EXPECT_TRUE(document.paragraphs[2].inlines.empty());

    // The newline right after a block tag and right before its end belongs to the markup.
    const RichTextDocument centered = RichText::parse("intro\n[center]\ntitle\n[/center]\nafter");
    ASSERT_EQ(centered.paragraphs.size(), 3U);
    EXPECT_FALSE(centered.paragraphs[0].align);
    EXPECT_EQ(centered.paragraphs[1].align, Alignment::Center);
    EXPECT_EQ(centered.paragraphs[1].inlines[0].text, U"title");
    EXPECT_EQ(centered.paragraphs[2].inlines[0].text, U"after");
    EXPECT_EQ(RichText::parse("").paragraphs.size(), 1U);
}

TEST_F(RichTextMarkupTest, NumbersListsAndIndentsBlocks) {
    const RichTextDocument document = RichText::parse("[ol type=I]\none\ntwo\n[ol type=a]\nsub\n[/ol]\nthree\n[/ol][ul bullet=*]dot[/ul][p align=fill indent=2]para[/p][right]r[/right][ol type=A]x\n\ny[/ol]");
    const auto& paragraphs = document.paragraphs;
    ASSERT_EQ(paragraphs.size(), 10U);
    EXPECT_EQ(paragraphs[0].marker, U"I.");
    EXPECT_EQ(paragraphs[1].marker, U"II.");
    EXPECT_EQ(paragraphs[2].marker, U"a.");
    EXPECT_FLOAT_EQ(paragraphs[2].indent, 2.0F);
    EXPECT_EQ(paragraphs[3].marker, U"III.");
    EXPECT_EQ(paragraphs[4].marker, U"*");
    EXPECT_EQ(paragraphs[5].align, Alignment::Fill);
    EXPECT_FLOAT_EQ(paragraphs[5].indent, 2.0F);
    EXPECT_EQ(paragraphs[6].align, Alignment::Right);

    // A blank line inside a list takes no number.
    EXPECT_EQ(paragraphs[7].marker, U"A.");
    EXPECT_TRUE(paragraphs[8].marker.empty());
    EXPECT_EQ(paragraphs[9].marker, U"B.");
    EXPECT_EQ(RichText::parse("[ol type=i]a\nb\nc\nd[/ol]").paragraphs[3].marker, U"iv.");
    EXPECT_EQ(RichText::parse("[ol start=7]a\nb[/ol]").paragraphs[1].marker, U"8.");
    const RichTextDocument empty = RichText::parse("[ol start=3][/ol]");
    ASSERT_EQ(empty.paragraphs.size(), 1U);
    EXPECT_EQ(empty.paragraphs[0].marker, U"3.");
    EXPECT_TRUE(empty.paragraphs[0].inlines.empty());
    EXPECT_EQ(RichText::parse("a\n[p][/p]").paragraphs.size(), 2U);
    EXPECT_EQ(RichText::parse("[ol]" + std::string(27, 'x') + "[/ol]").paragraphs[0].marker, U"1.");
}

TEST_F(RichTextMarkupTest, ReadsObjectsLinksHintsAndRevealTags) {
    const RichTextDocument document = RichText::parse("[url]https://haylen.dev[/url] [url=\"shop item\"]buy[/url] [hint=Costs 5 coins]price[/hint][img=icons/coin.png width=24 region=0,0,16,16 color=#80FFFFFF valign=top][icon=jump height=30][pause=0.5][speed=2]fast[/speed][hr width=50% height=4 color=red]");
    ASSERT_EQ(document.links.size(), 2U);
    EXPECT_EQ(document.links[0], "https://haylen.dev");
    EXPECT_EQ(document.links[1], "shop item");
    EXPECT_EQ(document.hints[0], "Costs 5 coins");
    EXPECT_EQ(RichText::parse("[url][dropcap]h[/dropcap]ttps://haylen.dev[/url]").links.at(0), "https://haylen.dev");

    ASSERT_EQ(document.images.size(), 1U);
    EXPECT_EQ(document.images[0].path, "icons/coin.png");
    EXPECT_EQ(document.images[0].width, 24.0F);
    EXPECT_FALSE(document.images[0].height);
    EXPECT_EQ(document.images[0].region, math::Rect2D(0.0F, 0.0F, 16.0F, 16.0F));
    EXPECT_EQ(document.images[0].align, RichTextDocument::VerticalAlign::Top);
    EXPECT_EQ(document.icons[0].name, "jump");
    EXPECT_EQ(document.icons[0].height, 30.0F);

    const auto& inlines = document.paragraphs[0].inlines;
    const auto pause = std::find_if(inlines.begin(), inlines.end(), [](const RichTextDocument::Inline& item) { return item.kind == Kind::Pause; });
    ASSERT_NE(pause, inlines.end());
    EXPECT_FLOAT_EQ(pause->seconds, 0.5F);
    EXPECT_FLOAT_EQ(document.styles[inlines.back().style].revealSpeed, 2.0F);

    const RichTextDocument::Paragraph& rule = document.paragraphs.back();
    EXPECT_EQ(rule.kind, RichTextDocument::Paragraph::Kind::Rule);
    EXPECT_FLOAT_EQ(rule.ruleWidth, 0.5F);
    EXPECT_FLOAT_EQ(rule.ruleThickness, 4.0F);
}

TEST_F(RichTextMarkupTest, RecordsEffectsAndBuildsTablesAndDropCaps) {
    const RichTextDocument document = RichText::parse("[wave amp=40][sparkle=3]x[/sparkle][/wave]\n[table=2]\n[cell bg=#202020 border=white padding=6]a[/cell][cell]b\nc[/cell]\n[cell][b]d[/b][/cell]\n[/table]\n[dropcap size=64 color=red margin=8]O[/dropcap]nce upon a time");
    ASSERT_EQ(document.effects.size(), 2U);
    EXPECT_EQ(document.effects[0].name, "wave");
    EXPECT_EQ(document.effects[0].parameters.at("amp"), "40");
    EXPECT_EQ(document.effects[1].parameters.at("value"), "3");
    EXPECT_EQ(document.effects[1].column, 14U);
    EXPECT_EQ(document.styles[document.paragraphs[0].inlines[0].style].effects, (std::vector<std::size_t>{0, 1}));

    ASSERT_EQ(document.tables.size(), 1U);
    const RichTextDocument::Table& table = document.tables[0];
    EXPECT_EQ(table.columns, 2U);
    ASSERT_EQ(table.cells.size(), 3U);
    EXPECT_EQ(table.cells[0].background, math::Color::fromHex(0x202020FFU));
    EXPECT_FLOAT_EQ(table.cells[0].padding, 6.0F);
    EXPECT_EQ(table.cells[1].paragraphs.size(), 2U);
    EXPECT_EQ(document.paragraphs[1].kind, RichTextDocument::Paragraph::Kind::Table);

    const RichTextDocument::Paragraph& story = document.paragraphs[2];
    ASSERT_TRUE(story.dropCap);
    EXPECT_EQ(story.dropCap->text, U"O");
    EXPECT_FLOAT_EQ(story.dropCap->margin, 8.0F);
    EXPECT_EQ(document.styles[story.dropCap->style].size, 64.0F);
    EXPECT_EQ(story.inlines[0].text, U"nce upon a time");
}

TEST_F(RichTextMarkupTest, ReportsMalformedMarkupWithItsPlace) {
    EXPECT_EQ(errorOf("ok [/b]"), "Rich text markup at line 1, column 4: The tag \"[/b]\" closes nothing.");
    EXPECT_EQ(errorOf("[b]\n [i]x[/b]"), "Rich text markup at line 2, column 6: The tag \"[/b]\" closes \"[i]\", which is still open.");
    EXPECT_EQ(errorOf("é[b]never"), "Rich text markup at line 1, column 2: The tag \"[b]\" is never closed.");
    EXPECT_EQ(errorOf("a [b"), "Rich text markup at line 1, column 3: A tag has no closing bracket.");
    EXPECT_EQ(errorOf("[color=blurple]x[/color]"), "Rich text markup at line 1, column 1: The value \"blurple\" is not a color. Use a name such as \"red\" or \"#RRGGBB\" or \"#AARRGGBB\".");
    EXPECT_EQ(errorOf("[size=big]x[/size]"), "Rich text markup at line 1, column 1: The value \"big\" is not a number for the size of \"[size]\".");
    EXPECT_EQ(errorOf("[b=1]x[/b]"), "Rich text markup at line 1, column 1: The tag \"[b]\" takes no value.");
    EXPECT_EQ(errorOf("[color]x[/color]"), "Rich text markup at line 1, column 1: The tag \"[color]\" needs a value, as in \"[color=...]\".");
    EXPECT_EQ(errorOf("[img=a.png spin=2]"), "Rich text markup at line 1, column 1: The tag \"[img]\" has no attribute named \"spin\".");
    EXPECT_EQ(errorOf("[ol start=0]a[/ol]"), "Rich text markup at line 1, column 1: The start of \"[ol]\" must be a whole number from 1 to 1000000.");
    EXPECT_EQ(errorOf("[ol type=x]a[/ol]"), "Rich text markup at line 1, column 1: The type of \"[ol]\" must be \"1\", \"a\", \"A\", \"i\" or \"I\".");
    EXPECT_EQ(errorOf("[table=2]text[/table]"), "Rich text markup at line 1, column 10: Text inside a \"[table]\" must be inside a \"[cell]\".");
    EXPECT_EQ(errorOf("[cell]x[/cell]"), "Rich text markup at line 1, column 1: A \"[cell]\" goes directly inside a \"[table]\".");
    EXPECT_EQ(errorOf("[table=1][cell][table=1][/table][/cell][/table]"), "Rich text markup at line 1, column 16: Tables cannot be nested.");
    EXPECT_EQ(errorOf("x[dropcap]A[/dropcap]"), "Rich text markup at line 1, column 2: A \"[dropcap]\" must start its paragraph.");
    EXPECT_EQ(errorOf("[wave amp]x[/wave]"), "Rich text markup at line 1, column 1: The attribute \"amp\" of \"[wave]\" needs a value.");
    EXPECT_EQ(errorOf("[hr width=5]"), "Rich text markup at line 1, column 1: The width of \"[hr]\" is a percentage such as \"50%\".");
    EXPECT_EQ(errorOf("[pause=-1]"), "Rich text markup at line 1, column 1: A \"[pause]\" cannot last a negative time.");
    EXPECT_EQ(errorOf("[]"), "Rich text markup at line 1, column 1: The markup \"[]\" has no tag name.");
}

// Markup numbers are finite, so an infinite or undefined size, alpha, pause or column count is reported instead of reaching the layout.
TEST_F(RichTextMarkupTest, RefusesNumbersThatAreNotFinite) {
    EXPECT_EQ(errorOf("[size=inf]x[/size]"), "Rich text markup at line 1, column 1: The value \"inf\" is not a number for the size of \"[size]\".");
    EXPECT_EQ(errorOf("[alpha=nan]x[/alpha]"), "Rich text markup at line 1, column 1: The value \"nan\" is not a number for the alpha of \"[alpha]\".");
    EXPECT_EQ(errorOf("[pause=nan]"), "Rich text markup at line 1, column 1: The value \"nan\" is not a number for the seconds of \"[pause]\".");
    EXPECT_EQ(errorOf("[table=inf][/table]"), "Rich text markup at line 1, column 1: The value \"inf\" is not a number for the column count of \"[table]\".");
    EXPECT_EQ(errorOf("[table=1e20][/table]"), "Rich text markup at line 1, column 1: A \"[table]\" needs a whole number of columns from 1 to 64.");
    EXPECT_EQ(errorOf("[table=65][/table]"), "Rich text markup at line 1, column 1: A \"[table]\" needs a whole number of columns from 1 to 64.");
}

// Markup reaches an app from other people, such as a chat, so every length, time and factor has a bound that keeps the layout and the reveal in numbers.
TEST_F(RichTextMarkupTest, RefusesNumbersThatNoLayoutHolds) {
    constexpr std::array<std::pair<std::string_view, std::string_view>, 11> kRefusals{{
        {"[size=1e38]x[/size]", "The value \"1e38\" for the size of \"[size]\" reaches past 1000000."},
        {"[size=1e-9]x[/size]", "The size of \"[size]\" must be at least 0.001."},
        {"[size=0]x[/size]", "The size of \"[size]\" must be at least 0.001."},
        {"[shadow=2,-1e30]x[/shadow]", "The value \"-1e30\" for the y of \"[shadow]\" reaches past 1000000."},
        {"[outline=-1]x[/outline]", "The width of \"[outline]\" cannot be negative."},
        {"[glow=-1]x[/glow]", "The width of \"[glow]\" cannot be negative."},
        {"[table=1][cell padding=-4]x[/cell][/table]", "The padding of \"[cell]\" cannot be negative."},
        {"[p indent=1e30]x[/p]", "The value \"1e30\" for the indent of \"[p]\" reaches past 1000000."},
        {"[pause=1e30]", "The value \"1e30\" for the seconds of \"[pause]\" reaches past 1000000."},
        {"[img=a.png region=0,0,0,16]", "The region of \"[img]\" needs a width and a height of at least 0.001."},
        {"[speed=1e-9]x[/speed]", "The factor of \"[speed]\" with those of the tags around it must be from 0.001 to 1000."},
    }};
    for (const auto& [markup, problem] : kRefusals) {
        const std::string error = errorOf(std::string(markup));
        EXPECT_TRUE(error.ends_with(problem)) << error;
    }

    // Factors multiply with those of the tags around them, so tags inside each other stop at the same bounds.
    EXPECT_EQ(errorOf("[size=5000%][size=5000%]x[/size][/size]"), "Rich text markup at line 1, column 13: The factor of \"[size]\" with those of the tags around it must be from 0.001 to 1000.");
    EXPECT_EQ(errorOf("[size=5000%][size=24]x[/size][/size]"), "no error");
}

// Every item of a list shows its marker, so a marker stays short whatever the markup asks for.
TEST_F(RichTextMarkupTest, KeepsTheMarkersOfListsShort) {
    const RichTextDocument document = RichText::parse("[ol type=I start=3999]a\nb[/ol]");
    ASSERT_EQ(document.paragraphs.size(), 2U);
    EXPECT_EQ(document.paragraphs[0].marker, U"MMMCMXCIX.");
    EXPECT_EQ(document.paragraphs[1].marker, U"4000.");

    const std::string bullet(65, '*');
    EXPECT_EQ(errorOf("[ul bullet=" + bullet + "]a[/ul]"), "Rich text markup at line 1, column 1: The \"bullet\" of \"[ul]\" is one line of at most 64 characters.");
}

// A bracket between a table and its first cell is text outside a cell.
TEST_F(RichTextMarkupTest, RefusesBracketsOutsideTheCellsOfATable) {
    EXPECT_EQ(errorOf("[table=1][lb][cell]x[/cell][/table]"), "Rich text markup at line 1, column 10: Text inside a \"[table]\" must be inside a \"[cell]\".");
}

// Errors count lines at every paragraph separator the parser ends paragraphs at, with CRLF as one line end.
TEST_F(RichTextMarkupTest, PlacesErrorsAfterEveryKindOfLineEnd) {
    EXPECT_EQ(errorOf("a\r[/b]"), "Rich text markup at line 2, column 1: The tag \"[/b]\" closes nothing.");
    EXPECT_EQ(errorOf("a\r\n[/b]"), "Rich text markup at line 2, column 1: The tag \"[/b]\" closes nothing.");
    EXPECT_EQ(errorOf("a\u2029b [/b]"), "Rich text markup at line 2, column 3: The tag \"[/b]\" closes nothing.");
}

// The parsed table keeps the indent of its block.
TEST_F(RichTextMarkupTest, GivesTablesTheIndentOfTheirBlock) {
    const RichTextDocument document = RichText::parse("[p indent=2][table=1][cell]x[/cell][/table][/p]");
    const auto table = std::ranges::find(document.paragraphs, RichTextDocument::Paragraph::Kind::Table, &RichTextDocument::Paragraph::kind);
    ASSERT_NE(table, document.paragraphs.end());
    EXPECT_FLOAT_EQ(table->indent, 2.0F);
}

// A gradient tag spreads its colors evenly unless it names their offsets, and runs from the top down unless it names an angle.
TEST_F(RichTextMarkupTest, ReadsGradientsWithTheirOffsetsAndAngle) {
    const RichTextDocument even = RichText::parse("[gradient=gold,#FF8000,red]x[/gradient]");
    ASSERT_TRUE(even.styles.back().gradient);
    const Gradient& spread = *even.styles.back().gradient;
    ASSERT_EQ(spread.getStops().size(), 3U);
    EXPECT_FLOAT_EQ(spread.getStops()[1].offset, 0.5F);
    EXPECT_EQ(spread.getStops()[1].color.toRgba8(), math::Color::fromHex(0xFF8000FFU).toRgba8());
    EXPECT_FLOAT_EQ(spread.getAngle(), Gradient::kDown);

    const RichTextDocument placed = RichText::parse("[gradient=white,black offsets=0.25,0.75 angle=0]x[/gradient]");
    const Gradient& sideways = *placed.styles.back().gradient;
    EXPECT_FLOAT_EQ(sideways.getStops()[0].offset, 0.25F);
    EXPECT_FLOAT_EQ(sideways.getStops()[1].offset, 0.75F);
    EXPECT_FLOAT_EQ(sideways.getAngle(), 0.0F);

    EXPECT_EQ(errorOf("[gradient=red,red,red,red,red]x[/gradient]"), "Rich text markup at line 1, column 1: A \"[gradient]\" holds at most 4 colors.");
    EXPECT_EQ(errorOf("[gradient=red,blue offsets=0]x[/gradient]"), "Rich text markup at line 1, column 1: The \"offsets\" of \"[gradient]\" give one offset for each color.");
    EXPECT_EQ(errorOf("[gradient=red,blue offsets=0.8,0.2]x[/gradient]"), "Rich text markup at line 1, column 1: The \"offsets\" of \"[gradient]\" go from 0 to 1 in increasing order.");
    EXPECT_EQ(errorOf("[gradient=red,teal-ish]x[/gradient]"), "Rich text markup at line 1, column 1: The value \"teal-ish\" is not a color. Use a name such as \"red\" or \"#RRGGBB\" or \"#AARRGGBB\".");
    EXPECT_EQ(errorOf("[gradient=red spin=1]x[/gradient]"), "Rich text markup at line 1, column 1: The tag \"[gradient]\" has no attribute named \"spin\".");
}

} // namespace haylen::text
