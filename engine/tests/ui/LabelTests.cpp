#include <gtest/gtest.h>

#include <cmath>
#include <cstddef>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Geometry2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/SystemFonts.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/TestPaths.hpp"
#include "support/UiFixture.hpp"

namespace haylen::ui {

class LabelTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Runs a frame and returns the bounds of the blocks of text the renderer drew on the screen, in UI coordinates.
    [[nodiscard]] std::vector<math::Rect2D> drawText() {
        std::vector<math::Rect2D> blocks;
        graphics2d::Renderer2D& renderer = getEngine().getService<haylen::graphics2d::Renderer2D>();
        // clang-format off
        core::Connection overlay = renderer.addCanvasOverlay([&blocks](graphics2d::Renderer2D& drawing) {
            drawing.visitDrawn([&blocks](const graphics2d::Renderer2D::Drawn& drawn) {
                if (drawn.text) {
                    blocks.push_back(math::Geometry2D::bounds(drawn.corners));
                }
            });
        });
        // clang-format on
        frames();
        overlay.disconnect();

        for (math::Rect2D& block : blocks) {
            block = block.translated(-getEngine().getService<graphics::Viewport>().getVisibleRect().getMin());
        }

        return blocks;
    }
};

// A label that does not wrap keeps the line breaks of its text, shortens each line to its width and centers the block of lines in its height, instead of drawing every line from a box of one line.
TEST_F(LabelTest, KeepsTheLinesOfATextThatDoesNotWrapInsideTheLabel) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "lines", "wrap": false, "width": 260, "text": "The first line is far too long for the label\nSecond\nThird"}]})");
    const float line = getUi().getTheme().getFont(Theme::Font::Body).size;
    const math::Rect2D box = getBounds(*gui, "lines");
    EXPECT_GE(box.height, line * 3.0F);

    const std::vector<math::Rect2D> blocks = drawText();
    ASSERT_EQ(blocks.size(), 1U);
    const math::Rect2D& text = blocks.front();
    EXPECT_GT(text.height, line * 2.5F);
    EXPECT_NEAR(text.getCenter().y, box.getCenter().y, line * 0.25F);
    // Glyph quads reach a little past the letters, by the spread of their distance field.
    const float spread = line * 0.2F;
    EXPECT_GE(text.x, box.x - spread);
    EXPECT_LE(text.getRight(), box.getRight() + spread);

    // In a taller box the block of lines stays in the middle.
    gui->set("lines", {{"height", 400}});
    const std::vector<math::Rect2D> centered = drawText();
    ASSERT_EQ(centered.size(), 1U);
    EXPECT_NEAR(centered.front().getCenter().y, getBounds(*gui, "lines").getCenter().y, line * 0.25F);
}

// The name that a player wrote in Japanese shows in a label that nothing changes, once the font of the system that draws it arrived, and the label takes the width of its letters.
TEST_F(LabelTest, ShowsTheLettersOfAFontOfTheSystemOnceItArrives) {
    getFixture().device().addSystemFont(U"日本語", (test::TestPaths::getData() / "fonts" / "mplus-1p-regular.ttf").string());
    auto gui = mount(R"({"kind": "row", "children": [{"kind": "label", "id": "name", "text": "日本語"}]})");
    text::FontLibrary& library = getEngine().getService<text::FontLibrary>();
    ASSERT_TRUE(getFixture().frameUntil([&library] { return !library.getSystemFonts()->getFaces().empty(); }));
    frames(2);
    const float size = getUi().getTheme().getFont(Theme::Font::Body).size;
    EXPECT_GT(getBounds(*gui, "name").width, size * 2.5F);
    EXPECT_FALSE(drawText().empty());
}

// The padding of the style of a label takes room around its text and keeps the text inside it, whether the lines wrap from the top or sit in the middle.
TEST_F(LabelTest, DrawsItsTextInsideThePaddingOfItsStyle) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "boxed", "width": 300, "text": "Snappy", "style": {"padding": {"top": 30, "left": 40}}}]})");
    const float spread = getUi().getTheme().getFont(Theme::Font::Body).size * 0.2F;
    const math::Rect2D box = getBounds(*gui, "boxed");

    const std::vector<math::Rect2D> wrapped = drawText();
    ASSERT_EQ(wrapped.size(), 1U);
    EXPECT_GE(wrapped.front().x, box.x + 40.0F - spread);
    EXPECT_GE(wrapped.front().y, box.y + 30.0F - spread);

    gui->set("boxed", {{"wrap", false}});
    const std::vector<math::Rect2D> single = drawText();
    ASSERT_EQ(single.size(), 1U);
    EXPECT_GE(single.front().x, box.x + 40.0F - spread);
    EXPECT_GE(single.front().y, box.y + 30.0F - spread);
}

// A button with a padding presses anywhere on its box, while its label lies inside the padding.
TEST_F(LabelTest, KeepsTheLabelOfAPaddedButtonInsideThePaddingWhileTheBoxPresses) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "button", "id": "save", "text": "Save", "style": {"padding": {"left": 120}}}]})");
    const float spread = getUi().getTheme().getFont(Theme::Font::Button).size * 0.2F;
    const math::Rect2D box = getBounds(*gui, "save");

    const std::vector<math::Rect2D> labels = drawText();
    ASSERT_EQ(labels.size(), 1U);
    EXPECT_GE(labels.front().x, box.x + 120.0F - spread);

    click(box.getMin() + math::Vec2{6.0F, box.height * 0.5F});
    EXPECT_EQ(findLastEvent("click").id, "save");
}

// A text field with a padding keeps its text inside the padding, while its field takes the whole box.
TEST_F(LabelTest, KeepsTheTextOfAPaddedFieldInsideThePadding) {
    auto gui = mount(R"({"kind": "column", "padding": 40, "children": [{"kind": "textField", "id": "name", "value": "Mara", "width": 400, "style": {"padding": {"left": 100}}}]})");
    const float spread = getUi().getTheme().getFont(Theme::Font::Body).size * 0.2F;
    const math::Rect2D box = getBounds(*gui, "name");

    const std::vector<math::Rect2D> texts = drawText();
    ASSERT_EQ(texts.size(), 1U);
    EXPECT_GE(texts.front().x, box.x + 100.0F - spread);
    EXPECT_LE(texts.front().getRight(), box.getRight() + spread);
}

// A label that does not wrap draws a text that is too wide smaller, down to its smallest scale, and shortens it only below that scale.
TEST_F(LabelTest, ShrinksATextThatIsTooWideBeforeItShortensIt) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "title", "wrap": false, "width": 200, "minScale": 0.4, "text": "A long title of the general store of the island"}]})");
    const float line = getUi().getTheme().getFont(Theme::Font::Body).size;
    const math::Rect2D box = getBounds(*gui, "title");
    const float spread = line * 0.2F;

    const std::vector<math::Rect2D> shrunk = drawText();
    ASSERT_EQ(shrunk.size(), 1U);
    EXPECT_LT(shrunk.front().height, line * 0.9F);
    EXPECT_GT(shrunk.front().width, box.width * 0.8F);
    EXPECT_LE(shrunk.front().getRight(), box.getRight() + spread);

    // At the full size the same text no longer fits and ends with an ellipsis at the height of its font.
    gui->set("title", {{"minScale", 1}});
    const std::vector<math::Rect2D> shortened = drawText();
    ASSERT_EQ(shortened.size(), 1U);
    EXPECT_GT(shortened.front().height, line * 0.9F);
    EXPECT_LE(shortened.front().getRight(), box.getRight() + spread);
}

// A label whose wrapped lines are taller than its height draws them smaller, down to its smallest scale, until they fit.
TEST_F(LabelTest, ShrinksWrappedLinesThatAreTallerThanTheLabel) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "label", "id": "story", "width": 300, "height": 90, "minScale": 0.3, "text": "The tide rose over the reef while the crew counted the coins of the old wreck and sang."}]})");
    const math::Rect2D box = getBounds(*gui, "story");
    const float spread = getUi().getTheme().getFont(Theme::Font::Body).size * 0.2F;

    const std::vector<math::Rect2D> fitted = drawText();
    ASSERT_EQ(fitted.size(), 1U);
    EXPECT_LE(fitted.front().height, box.height + spread * 2.0F);

    gui->set("story", {{"minScale", 1}});
    const std::vector<math::Rect2D> full = drawText();
    ASSERT_EQ(full.size(), 1U);
    EXPECT_GT(full.front().height, box.height + spread * 2.0F);
}

// The monospace role of the built-in themes draws with a monospace font, so every character takes the same width and columns of code and numbers line up.
TEST_F(LabelTest, DrawsTheMonospaceRoleWithAMonospaceFont) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "label", "id": "narrow", "font": "monospace", "text": "iiiiiiii"},
        {"kind": "label", "id": "wide", "font": "monospace", "text": "MMMMMMMM"},
        {"kind": "label", "id": "digits", "font": "monospace", "text": "11111111"}
    ]})");
    // clang-format on
    EXPECT_EQ(getUi().getTheme().getFont(Theme::Font::Monospace).font, text::FontLibrary::kMonospaceName);
    EXPECT_EQ(getBounds(*gui, "narrow").width, getBounds(*gui, "wide").width);
    EXPECT_EQ(getBounds(*gui, "digits").width, getBounds(*gui, "wide").width);
}

// Check boxes, toggles, radio buttons and buttons wrap a label longer than their width onto more lines, as labels do, and grow taller to hold them, instead of cutting it with an ellipsis.
TEST_F(LabelTest, WrapsTheLabelsOfChoicesAndButtons) {
    const std::string text = "Limit the coin sound to four voices at once and drop the oldest";
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "column", "width": 420, "alignItems": "stretch", "children": [
        {"kind": "checkbox", "id": "check", "text": ")" + text + R"("},
        {"kind": "toggle", "id": "toggle", "text": ")" + text + R"("},
        {"kind": "radioGroup", "id": "radio", "items": [{"id": "one", "text": ")" + text + R"("}]},
        {"kind": "button", "id": "button", "text": ")" + text + R"("}
    ]}]})");
    // clang-format on
    frames(2);
    const float control = getUi().getTheme().getMetric(Theme::Metric::ControlHeight);
    for (const char* id : {"check", "toggle", "radio", "button"}) {
        EXPECT_GT(getBounds(*gui, id).height, control) << id;
        EXPECT_LE(getBounds(*gui, id).width, 420.0F) << id;
    }

    const DrawListPlayer::Drawn frame = inspect(getUi());
    int whole = 0;
    for (const DrawListPlayer::DrawnText& drawn : frame.texts) {
        whole += drawn.content == text ? 1 : 0;
    }

    EXPECT_EQ(whole, 4);
}

// A word wider than its room breaks between its characters, and whatever shows it is as tall as the lines that it draws, in a column, in a row, at a width of its own and in the controls whose labels wrap.
TEST_F(LabelTest, HoldsEveryLineOfAWordWiderThanItsRoom) {
    const std::string word = "marotikaruhenopalokailanomikoratenevisuruhenotimuhapalokai";
    // clang-format off
    const std::vector<std::string> cases{
        R"({"kind": "column", "width": 260, "children": [{"kind": "label", "id": "word", "text": ")" + word + R"("}]})",
        R"({"kind": "row", "width": 260, "children": [{"kind": "label", "id": "word", "text": ")" + word + R"("}]})",
        R"({"kind": "row", "width": 260, "children": [{"kind": "label", "id": "word", "grow": 1, "text": ")" + word + R"("}]})",
        R"({"kind": "row", "children": [{"kind": "label", "id": "word", "width": 260, "text": ")" + word + R"("}]})",
        R"({"kind": "stack", "width": 260, "children": [{"kind": "label", "id": "word", "text": ")" + word + R"("}]})",
        R"({"kind": "scroll", "width": 260, "height": 400, "children": [{"kind": "label", "id": "word", "text": ")" + word + R"("}]})",
        R"({"kind": "row", "width": 260, "children": [{"kind": "button", "id": "word", "text": ")" + word + R"("}]})",
        R"({"kind": "column", "width": 260, "children": [{"kind": "checkbox", "id": "word", "text": ")" + word + R"("}]})",
    };
    // clang-format on

    for (const std::string& tree : cases) {
        auto gui = mount(R"({"kind": "column", "children": [)" + tree + "]}");
        frames(2);
        const math::Rect2D bounds = getBounds(*gui, "word");
        EXPECT_LE(bounds.width, 260.0F) << tree;

        const DrawListPlayer::Drawn frame = inspect(getUi());
        ASSERT_EQ(frame.texts.size(), 1U) << tree;
        const DrawListPlayer::DrawnText& drawn = frame.texts.front();
        ASSERT_NE(drawn.family, nullptr) << tree;
        const std::shared_ptr<const text::Layout> laid = drawn.family->layout(drawn.content, drawn.style);
        EXPECT_GT(laid->lines.size(), 1U) << tree;
        EXPECT_GE(bounds.height, laid->size.y) << tree;
        getUi().unmount(*gui);
    }
}

// The rows of lists and trees and of the menu of a combo grow by their caption too as the text scale grows, so no caption reaches the title of the next row.
TEST_F(LabelTest, GivesTheCaptionsOfRowsTheirRoomAtEveryTextScale) {
    const std::string items = R"([{"id": "a", "text": "First", "caption": "One"}, {"id": "b", "text": "Second", "caption": "Two"}, {"id": "c", "text": "Third", "caption": "Three"}])";
    for (const std::string kind : {"list", "tree", "combo"}) {
        for (const float scale : {1.0F, 2.0F, 3.0F}) {
            getUi().setTextScale(scale);
            auto gui = mount(R"({"kind": "column", "children": [{"kind": ")" + kind + R"(", "id": "rows", "selected": "a", "items": )" + items + "}]}");
            frames(2);
            if (kind == "combo") {
                click(getBounds(*gui, "rows").getCenter());
                frames(20);
            }

            const std::vector<math::Rect2D> blocks = drawText();
            ASSERT_GE(blocks.size(), 6U) << kind;
            for (std::size_t index = blocks.size() - 5; index < blocks.size(); ++index) {
                EXPECT_GE(blocks[index].y, blocks[index - 1].getBottom() - 0.5F) << kind << ' ' << scale << ' ' << index;
            }

            getUi().unmount(*gui);
            frames();
        }
    }

    getUi().setTextScale(1.0F);
}

// A label joins the letters of its role into ligatures, while the monospace role and a role whose style turns them off keep a glyph for every letter, as code and the names of functions need.
TEST_F(LabelTest, KeepsTheLettersOfCodeAndNamesApart) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "children": [
        {"kind": "label", "id": "prose", "text": "ffi"},
        {"kind": "label", "id": "code", "text": "ffi", "font": "monospace"},
        {"kind": "label", "id": "name", "text": "ffi", "style": {"fonts": {"body": {"ligatures": false}}}}
    ]})");
    // clang-format on
    frames(2);
    const DrawListPlayer::Drawn frame = inspect(getUi());
    const std::vector<DrawListPlayer::DrawnText>& texts = frame.texts;
    ASSERT_EQ(texts.size(), 3U);
    std::vector<std::size_t> glyphs;
    for (const DrawListPlayer::DrawnText& drawn : texts) {
        ASSERT_NE(drawn.family, nullptr);
        glyphs.push_back(drawn.family->layout(drawn.content, drawn.style)->glyphs.size());
    }

    EXPECT_LT(glyphs[0], 3U);
    EXPECT_EQ(glyphs[1], 3U);
    EXPECT_EQ(glyphs[2], 3U);
    EXPECT_FALSE(texts[1].style.ligatures);
}

// A label at a place between whole units keeps that place in its draw list, which may replay at any offset and scale, and its text snaps to the pixels of the screen as it draws, so its strokes stay as crisp as those of a label on whole units.
TEST_F(LabelTest, SnapsItsTextToThePixelsOfTheScreenWhereverItSits) {
    // clang-format off
    auto gui = mount(R"({"kind": "column", "padding": 10.4, "children": [
        {"kind": "label", "id": "title", "text": "Bag"}
    ]})");
    // clang-format on
    frames(2);
    const DrawListPlayer::Drawn frame = inspect(getUi());
    ASSERT_EQ(frame.texts.size(), 1U);
    const DrawListPlayer::DrawnText& drawn = frame.texts.front();
    EXPECT_TRUE(drawn.style.pixelSnap);
    EXPECT_NEAR(drawn.origin.x, getBounds(*gui, "title").x, 0.001F);
}

} // namespace haylen::ui
