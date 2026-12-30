#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "HyphensPlugin.h"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/test/FakeTextLanguageSegmenter.hpp"
#include "haylen/text/Balance.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/LanguageSegmenter.hpp"
#include "haylen/text/LanguageSegmenterClient.hpp"
#include "haylen/text/LanguageSegmenters.hpp"
#include "haylen/text/LanguageSegmentersClient.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Segmenter.hpp"
#include "haylen/text/Typesetter.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"

namespace haylen::text {

// Splits text by the rules of segmenters that plugins add in C++ and through the contract.
class LanguageSegmentersTest : public ::testing::Test {
  protected:
    // Lets a line break after every letter x and nowhere else inside the text.
    class CrossSegmenter final : public LanguageSegmenter {
      public:
        void segmentLines(std::u32string_view text, std::string_view, std::span<Segmenter::Break> breaks) override {
            for (std::size_t index = 0; index + 1 < text.size(); ++index) {
                breaks[index] = text[index] == U'x' ? Segmenter::Break::Mandatory : Segmenter::Break::Never;
            }
        }
    };

    [[nodiscard]] FontLibrary& library() {
        return fixture.engine().getService<FontLibrary>();
    }
    [[nodiscard]] LanguageSegmentersClient client() {
        return LanguageSegmentersClient(fixture.engine().findObject(core::Names::intern(LanguageSegmentersClient::kName)));
    }
    [[nodiscard]] std::size_t linesOf(std::string_view text) {
        return library().getDefaultFont()->layout(text, {.size = 10.0F, .maxWidth = 1000.0F})->lineCount;
    }

    // The sentence of the failure of a call.
    [[nodiscard]] static std::string refusal(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    static void writeBreak(HaylenSink breaks, std::uint32_t offset, LanguageSegmenterClient::BreakKind kind) {
        const HaylenTextLanguageSegmenterLineBreak place = LanguageSegmenterClient::LineBreak::toC({.offset = offset, .kind = kind, .next = nullptr});
        breaks.write(breaks.user, &place);
    }

    // The table of a plugin that brings no `segmentCharacters`, which lives longer than the engine that reads it.
    HaylenTextLanguageSegmenterTable withoutCharacters{};
    test::FakeTextLanguageSegmenter fake;
    test::EngineFixture fixture;
};

// Text laid out before a segmenter came or left is laid out again.
TEST_F(LanguageSegmentersTest, BreaksLinesByTheRulesOfASegmenterWhileItsOwnerLives) {
    EXPECT_EQ(linesOf("axb xc"), 1U);
    core::LifetimeSource plugin;
    library().getTypesetter()->getSegmenters().add(std::make_shared<CrossSegmenter>(), plugin.getLifetime());
    EXPECT_EQ(linesOf("axb xc"), 3U);
    EXPECT_EQ(library().getEngineFamily()->layout("axb xc", {.size = 10.0F, .maxWidth = 1000.0F})->lineCount, 1U);

    plugin.end();
    EXPECT_EQ(linesOf("axb xc"), 1U);
    EXPECT_THROW(static_cast<void>(library().getTypesetter()->getSegmenters().add(nullptr, {})), std::invalid_argument);
}

// A segmenter of the contract reads and writes places in bytes, which count two for the letter é, and a function that its table leaves out stays with the rules of the engine.
TEST_F(LanguageSegmentersTest, SplitsTextThroughASegmenterOfAPluginOfAnyLanguage) {
    const core::LifetimesClient lifetimes(fixture.engine().findObject(core::Names::intern(core::LifetimesClient::kName)));
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    // clang-format off
    fake.answers.segmentLines = [](std::string_view text, std::string_view language, std::span<const HaylenTextLanguageSegmenterLineBreak> found, HaylenSink breaks) {
        EXPECT_EQ(text, "é b c");
        EXPECT_EQ(language, "km");
        EXPECT_EQ(found.size(), 2U);
        EXPECT_EQ(found.front().offset, 3U);
        EXPECT_EQ(found.back().offset, 5U);
        writeBreak(breaks, 3, LanguageSegmenterClient::BreakKind::Mandatory);
        return true;
    };
    fake.answers.segmentScripts = [](std::string_view, std::span<const HaylenTextLanguageSegmenterScriptRun> found, HaylenSink runs) {
        EXPECT_EQ(found.size(), 1U);
        const HaylenTextLanguageSegmenterScriptRun run = LanguageSegmenterClient::ScriptRun::toC({.from = found.front().from, .to = found.front().to, .script = "Khmr", .next = nullptr});
        runs.write(runs.user, &run);
        return true;
    };
    // clang-format on
    HaylenObject plugin = fake.getObject();
    withoutCharacters = *static_cast<const HaylenTextLanguageSegmenterTable*>(plugin.table);
    withoutCharacters.segmentCharacters = nullptr;
    plugin.table = &withoutCharacters;
    client().add(LanguageSegmenterClient(plugin), owner);

    Segmenter segmenter(Typesetter::shareSegmenters(library().getTypesetter()));
    const std::u32string text = U"é b c";
    std::vector<Segmenter::Break> breaks;
    segmenter.findLineBreaks(text, "km", breaks);
    ASSERT_EQ(breaks.size(), 5U);
    EXPECT_EQ(breaks[1], Segmenter::Break::Mandatory);
    EXPECT_EQ(breaks[3], Segmenter::Break::Never);
    EXPECT_EQ(breaks[4], Segmenter::Break::Never);

    std::vector<bool> starts;
    segmenter.findGraphemeStarts(text, starts);
    EXPECT_EQ(starts, std::vector<bool>(5, true));

    std::vector<std::uint32_t> scripts;
    segmenter.findScripts(text, scripts);
    EXPECT_EQ(scripts, std::vector<std::uint32_t>(5, 0x4B686D72U));

    lifetimes.end(owner);
    segmenter.findLineBreaks(text, "km", breaks);
    EXPECT_EQ(breaks[1], Segmenter::Break::Allowed);
}

// A place inside a character, a break before the text and script runs with a hole fail with the reason instead of reaching the layout.
TEST_F(LanguageSegmentersTest, RefusesPlacesThatStartNoCharacterAndRunsThatLeaveTextOut) {
    std::uint32_t offset = 1;
    // clang-format off
    fake.answers.segmentLines = [&offset](std::string_view, std::string_view, std::span<const HaylenTextLanguageSegmenterLineBreak>, HaylenSink breaks) {
        writeBreak(breaks, offset, LanguageSegmenterClient::BreakKind::Allowed);
        return true;
    };
    fake.answers.segmentScripts = [](std::string_view, std::span<const HaylenTextLanguageSegmenterScriptRun>, HaylenSink runs) {
        const HaylenTextLanguageSegmenterScriptRun run = LanguageSegmenterClient::ScriptRun::toC({.from = 0, .to = 2, .script = "Latn", .next = nullptr});
        runs.write(runs.user, &run);
        return true;
    };
    // clang-format on
    client().add(fake.getClient(), test::Owners::make(fixture.engine()));

    Segmenter segmenter(Typesetter::shareSegmenters(library().getTypesetter()));
    std::vector<Segmenter::Break> breaks;
    EXPECT_NE(refusal([&] { segmenter.findLineBreaks(U"éa", {}, breaks); }).find("named the byte 1 of a text of 3 bytes, where no character starts"), std::string::npos);
    offset = 0;
    EXPECT_NE(refusal([&] { segmenter.findLineBreaks(U"éa", {}, breaks); }).find("broke a line before the first character"), std::string::npos);
    std::vector<std::uint32_t> scripts;
    EXPECT_NE(refusal([&] { segmenter.findScripts(U"éa", scripts); }).find("end at the byte 2 of a text of 3 bytes"), std::string::npos);
}

// Lays text out through an engine that runs the plugin of C that hyphenates words.
class HyphenationTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::shared_ptr<const Layout> lay(std::string_view text, float width, Balance balance = Balance::None) {
        return fixture.engine().getService<FontLibrary>().getDefaultFont()->layout(text, {.size = 20.0F, .maxWidth = width, .balance = balance});
    }
    [[nodiscard]] float measure(std::string_view text) {
        return lay(text, 0.0F)->size.x;
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-hyphens", .entry = &haylen_plugin_c_hyphens}}}};
};

// A word that does not fit in the rest of its line splits at the last syllable that fits there with its hyphen, which no character of the text holds.
TEST_F(HyphenationTest, SplitsAWordWithAHyphenOnlyWhereTheLineBreaks) {
    const std::string text = "go tomato";
    const std::size_t glyphs = lay(text, 0.0F)->glyphs.size();
    EXPECT_EQ(glyphs, 8U);

    const std::shared_ptr<const Layout> whole = lay(text, measure(text) + 1.0F);
    EXPECT_EQ(whole->lineCount, 1U);
    EXPECT_EQ(whole->glyphs.size(), glyphs);

    const float room = measure("go toma-") + 1.0F;
    const std::shared_ptr<const Layout> split = lay(text, room);
    ASSERT_EQ(split->lines.size(), 2U);
    EXPECT_EQ(split->glyphs.size(), glyphs + 1);
    EXPECT_EQ(split->characters.size(), text.size());
    EXPECT_EQ(split->lines[0].end, 7U);
    EXPECT_EQ(split->lines[1].begin, 7U);
    EXPECT_EQ(split->lines[1].end, text.size());
    EXPECT_GT(split->lines[0].box.width, measure("go toma"));
    EXPECT_LE(split->lines[0].box.width, room);
    EXPECT_FLOAT_EQ(split->characters[6].box.getRight(), split->lines[0].box.getRight());

    // Without room for the hyphen the word splits a syllable earlier, and without room for any syllable it moves whole.
    EXPECT_EQ(lay(text, measure("go toma") + 1.0F)->lines[0].end, 5U);
    EXPECT_EQ(lay("tomato banana", std::max(measure("tomato"), measure("banana")) + 1.0F)->lines[0].end, 7U);
}

// Every width that holds the widest syllable with its hyphen keeps each line inside it and shows a hyphen at every place that splits a word, also in a word that is wider than a whole line and follows others, and the narrowest width of the text counts the hyphen.
TEST_F(HyphenationTest, KeepsEveryLineInsideItsWidth) {
    const std::string text = "tomato banana go potato melodi";
    const std::size_t glyphs = lay(text, 0.0F)->glyphs.size();
    const float narrowest = lay(text, 0.0F)->minWidth;
    EXPECT_LT(narrowest, measure("tomato"));
    EXPECT_GE(narrowest, measure("ma-"));
    for (const Balance balance : {Balance::None, Balance::LastLine, Balance::AllLines}) {
        for (float width = narrowest; width < measure(text); width += 3.0F) {
            SCOPED_TRACE(testing::Message() << "The width " << width << " and the balance " << static_cast<int>(balance));
            const std::shared_ptr<const Layout> layout = lay(text, width, balance);
            std::size_t hyphens = 0;
            for (std::size_t index = 0; index < layout->lines.size(); ++index) {
                EXPECT_LE(layout->lines[index].box.width, width + 0.01F);
                hyphens += index > 0 && text[layout->lines[index].begin - 1] != ' ' ? 1U : 0U;
            }

            EXPECT_EQ(layout->glyphs.size(), glyphs + hyphens);
        }
    }
}

// A soft hyphen of the text shows nothing where the line goes on and a hyphen where it breaks, which stands at the left end of letters that read from the right.
TEST_F(HyphenationTest, ShowsASoftHyphenOnlyWhereTheLineBreaks) {
    const std::string text = "pq\u00ADrst";
    EXPECT_EQ(lay(text, 0.0F)->glyphs.size(), 5U);
    EXPECT_FLOAT_EQ(measure(text), measure("pqrst"));

    const std::shared_ptr<const Layout> split = lay(text, measure("pq-") + 1.0F);
    ASSERT_EQ(split->lines.size(), 2U);
    EXPECT_EQ(split->glyphs.size(), 6U);

    const std::shared_ptr<const Layout> reversed = lay("\u202Epq\u00ADrst", measure("pq-") + 1.0F);
    ASSERT_EQ(reversed->lines.size(), 2U);
    ASSERT_EQ(reversed->glyphs.size(), 6U);

    // The letter q stands left of the letter p, and the hyphen left of both, whose quad is low even with the margin that every glyph has around it.
    const auto leftmost = std::ranges::min_element(reversed->glyphs.begin(), reversed->glyphs.begin() + 3, {}, [](const Layout::Glyph& glyph) { return glyph.position.x; });
    EXPECT_LT(leftmost->size.y * 2.0F, reversed->glyphs[2].size.y);
}

// Code never takes a hyphen, which its reader would type.
TEST_F(HyphenationTest, LeavesCodeWithoutHyphens) {
    const std::shared_ptr<Font> font = fixture.engine().getService<FontLibrary>().getDefaultFont();
    const std::shared_ptr<const Layout> code = font->layout("go tomato", {.size = 20.0F, .maxWidth = measure("go toma-") + 1.0F, .balance = Balance::None, .code = true});
    EXPECT_EQ(code->glyphs.size(), 8U);
    EXPECT_EQ(code->lines[0].end, 3U);
}

} // namespace haylen::text
