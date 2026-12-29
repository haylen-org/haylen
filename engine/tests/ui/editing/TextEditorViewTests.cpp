#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Theme.hpp"
#include "support/UiFixture.hpp"
#include "ui/Typography.hpp"
#include "ui/editing/TextEditorView.hpp"

namespace haylen::ui {

class TextEditorViewTest : public ::testing::Test, public test::UiFixture {
  protected:
    // Lays out plain lines and counts them.
    class CountingShaper final : public TextEditorView::Shaper {
      public:
        [[nodiscard]] bool keepsLines() const noexcept override {
            return true;
        }
        [[nodiscard]] std::shared_ptr<const text::Layout> shapeLine(Context& context, std::size_t, std::string_view text, const text::Style& style) override {
            ++shaped;
            return Typography::layout(context, Theme::Font::Body, text, style);
        }

        std::size_t shaped = 0;
    };

    TextEditorViewTest() {
        frames(2);
        std::string source;
        for (int line = 0; line < 500; ++line) {
            source += "The harbor sleeps\n";
        }

        document = text::Document(source);
    }

    // Shows the document from a distance below its top and returns how many lines that laid out.
    [[nodiscard]] std::size_t show(double top) {
        shaper.shaped = 0;
        Context& context = getUi().getContext();
        view.update(context, shaper, document, Theme::Font::Body, Typography::getStyle(context, Theme::Font::Body, 600.0F), top, 400.0F);
        return shaper.shaped;
    }

    text::Document document;
    CountingShaper shaper;
    TextEditorView view;
};

// An editor at rest keeps the lines it laid out, and lays them out again once the scroll, the text, the hidden lines or the theme change.
TEST_F(TextEditorViewTest, LaysOutItsLinesAgainOnlyOnceSomethingChanged) {
    EXPECT_GT(show(0.0), 0U);
    EXPECT_EQ(show(0.0), 0U);
    EXPECT_GT(show(40.0), 0U);
    EXPECT_EQ(show(40.0), 0U);

    const text::ChangeSet changes(document.size(), {{.from = 0, .to = 3, .text = "One"}});
    const text::Document edited = changes.apply(document);
    view.edit(changes, edited);
    document = edited;
    EXPECT_GT(show(40.0), 0U);
    EXPECT_EQ(show(40.0), 0U);

    const TextEditorView::Hidden hidden{.first = 2, .last = 4};
    view.setHidden({&hidden, 1});
    EXPECT_GT(show(40.0), 0U);
    view.setHidden({&hidden, 1});
    EXPECT_EQ(show(40.0), 0U);

    getUi().setTextScale(1.5F);
    frames(2);
    EXPECT_GT(show(40.0), 0U);
}

} // namespace haylen::ui
