#include <gtest/gtest.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "support/EngineFixture.hpp"
#include "support/FontCollection.hpp"
#include "ui/editing/TextFieldLayout.hpp"

namespace haylen::ui {

// Lays out the text of a field in the Thai test font with lines far lower than its stacked marks, so its lines take different heights.
class TextFieldLayoutTest : public ::testing::Test {
  protected:
    test::EngineFixture fixture;
    std::shared_ptr<text::Font> thai = std::make_shared<text::TrueTypeFont>(fixture.engine().getGraphics(), test::FontCollection::setLineMetrics(test::FontCollection::read("noto-sans-thai-regular.ttf"), 300, -100, 0));
    std::string value = "กา\nที่ดี";
    std::u32string codePoints = core::Utf8::decode(value);
    std::shared_ptr<text::FontFamily> hebrew = std::make_shared<text::FontFamily>(text::FontFamily::Faces{.regular = fixture.engine().getService<text::FontLibrary>().getDefaultFont(), .fallbacks = {std::make_shared<text::TrueTypeFont>(fixture.engine().getGraphics(), test::FontCollection::read("noto-sans-hebrew-regular.ttf"))}});
};

// The caret, the boxes of a selection and the points that place the caret follow the box of each line, the taller line of stacked marks and the shorter one alike, and every line of a uniform field.
TEST_F(TextFieldLayoutTest, FollowsTheHeightOfEachLine) {
    for (const text::LineHeight lineHeight : {text::LineHeight::Natural, text::LineHeight::Uniform}) {
        const TextFieldLayout field(thai->layout(value, {.size = 40.0F, .lineHeight = lineHeight, .language = "th"}), codePoints);
        const text::Layout& laid = field.getLayout();
        ASSERT_EQ(laid.lines.size(), 2U);
        EXPECT_EQ(laid.lines[0].box.height < laid.lines[1].box.height, lineHeight == text::LineHeight::Natural);

        std::vector<math::Rect2D> boxes;
        field.getSelection(0, codePoints.size(), boxes);
        ASSERT_EQ(boxes.size(), 2U);

        for (std::size_t index = 0; index < laid.lines.size(); ++index) {
            const text::Layout::Line& line = laid.lines[index];
            const math::Rect2D caret = field.getCaret({line.begin});
            EXPECT_FLOAT_EQ(caret.y, line.box.y);
            EXPECT_FLOAT_EQ(caret.height, line.box.height);
            EXPECT_FLOAT_EQ(boxes[index].y, line.box.y);
            EXPECT_FLOAT_EQ(boxes[index].height, line.box.height);

            // A point near the top or the bottom of a line places the caret on that line.
            for (const float y : {line.box.y + 0.5F, line.box.getBottom() - 0.5F}) {
                const std::size_t hit = field.hitTest({line.box.x + 1.0F, y}).position;
                EXPECT_GE(hit, line.begin) << "Line " << index << " at " << y << ".";
                EXPECT_LE(hit, line.end) << "Line " << index << " at " << y << ".";
            }
        }

        EXPECT_GE(field.moveAlong({0}, true, 0.0F).position, laid.lines[1].begin);
    }
}

// Where a right-to-left run meets a left-to-right one, the caret splits: the main caret stands where the next character starts and the second where the one before it ends, while a caret inside one run stands alone.
TEST_F(TextFieldLayoutTest, SplitsTheCaretWhereTheDirectionChanges) {
    const std::string mixed = "שלום abc";
    const std::u32string mixedCodePoints = core::Utf8::decode(mixed);
    const TextFieldLayout field(hebrew->layout(mixed, {.size = 30.0F}), mixedCodePoints);
    const text::Layout& laid = field.getLayout();
    ASSERT_TRUE(laid.lines[0].rightToLeft);

    const std::optional<math::Rect2D> split = field.getSplitCaret({5});
    ASSERT_TRUE(split);
    const text::Layout::Character& lastLatin = *std::ranges::find(laid.characters, 8U, &text::Layout::Character::end);
    const text::Layout::Character& firstLatin = *std::ranges::find(laid.characters, 5U, &text::Layout::Character::begin);
    EXPECT_NEAR(field.getCaret({5}).x, firstLatin.box.x, 0.5F);
    EXPECT_NEAR(split->x, lastLatin.box.getRight(), 0.5F);

    EXPECT_FALSE(field.getSplitCaret({2}));
    EXPECT_FALSE(field.getSplitCaret({6}));
    EXPECT_FALSE(field.getSplitCaret({0}));
}

} // namespace haylen::ui
