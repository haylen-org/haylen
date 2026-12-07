#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

#include "haylen/text/Buffer.hpp"
#include "haylen/text/RuleHighlighter.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::text {

class RuleHighlighterTest : public ::testing::Test {
  protected:
    // The tokens of a line as `text:token` pieces joined by spaces.
    [[nodiscard]] std::string describe(const RuleHighlighter& highlighter, std::size_t line) const {
        std::vector<RangeSet::Range> found;
        highlighter.findTokens(line, found);
        std::string described;
        for (const RangeSet::Range& token : found) {
            described += (described.empty() ? "" : " ") + buffer.getDocument().getText(token.from, token.to) + ":" + highlighter.getRules().getTokens()[token.value];
        }

        return described;
    }

    [[nodiscard]] static std::shared_ptr<const HighlightRules> builtIn(std::string_view name) {
        return std::make_shared<const HighlightRules>(HighlightRules::getBuiltIn(name));
    }

    Buffer buffer;
};

TEST_F(RuleHighlighterTest, HighlightsLua) {
    buffer.reset(Document("local x = print(\"a\\\"b\", 0x1F, 2.5e-3) -- note\n--[==[ long ]] still\n]==] return [[s]]"));
    RuleHighlighter highlighter(builtIn("lua"), buffer);
    EXPECT_TRUE(highlighter.update(std::chrono::seconds(1)));
    EXPECT_EQ(describe(highlighter, 0), "local:keyword =:operator print:function (:punctuation \"a:string \\\":escape b\":string ,:punctuation 0x1F:number ,:punctuation 2.5e-3:number ):punctuation -- note:comment");
    EXPECT_EQ(describe(highlighter, 1), "--[==[ long ]] still:comment");
    EXPECT_EQ(describe(highlighter, 2), "]==]:comment return:keyword [[s]]:string");
}

TEST_F(RuleHighlighterTest, TurnsTheKeysOfJsonIntoProperties) {
    buffer.reset(Document("{\"key\": \"value\", \"n\": -1.5, \"ok\": true}"));
    RuleHighlighter highlighter(builtIn("json"), buffer);
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(1)));
    EXPECT_EQ(describe(highlighter, 0), "{:punctuation \"key\":property ::punctuation \"value\":string ,:punctuation \"n\":property ::punctuation -1.5:number ,:punctuation \"ok\":property ::punctuation true:constant }:punctuation");
}

// An edit that opens a comment highlights every later line again, and an edit that leaves the state of its line as it was stops after that line.
TEST_F(RuleHighlighterTest, HighlightsAgainOnlyWhatAnEditReaches) {
    std::string text;
    for (int line = 0; line < 1000; ++line) {
        text += "int value = 1;\n";
    }

    buffer.reset(Document(text));
    RuleHighlighter highlighter(builtIn("shader"), buffer);
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(5)));

    buffer.replace(buffer.getDocument().getLineStart(500), buffer.getDocument().getLineStart(500), "float ");
    EXPECT_TRUE(highlighter.update(std::chrono::nanoseconds(0)));
    EXPECT_EQ(describe(highlighter, 500), "float:type int:type =:operator 1:number ;:punctuation");

    buffer.replace(buffer.getDocument().getLineStart(10), buffer.getDocument().getLineStart(10), "/*");
    EXPECT_FALSE(highlighter.update(std::chrono::nanoseconds(0)));
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(5)));
    EXPECT_EQ(describe(highlighter, 999), "int value = 1;:comment");

    ASSERT_TRUE(buffer.undo());
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(5)));
    EXPECT_EQ(describe(highlighter, 999), "int:type =:operator 1:number ;:punctuation");
}

// Highlighting a line again after an edit that keeps its shape reuses the storage of the last pass.
TEST_F(RuleHighlighterTest, HighlightsAnEditedLineWithoutAllocating) {
    buffer.reset(Document("local a = 'one' -- two\nreturn a\n"));
    RuleHighlighter highlighter(builtIn("lua"), buffer);
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(1)));
    buffer.replace(6, 7, "b");
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(1)));
    buffer.replace(6, 7, "c");

    const test::AllocationTracker tracker;
    ASSERT_TRUE(highlighter.update(std::chrono::seconds(1)));
    EXPECT_EQ(tracker.getTotal(), 0U);
}

} // namespace haylen::text
