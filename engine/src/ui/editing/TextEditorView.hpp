#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/LineHeights.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/LayoutEnvironment.hpp"
#include "text/CaretPlace.hpp"
#include "text/ShownText.hpp"
#include "ui/editing/TextFieldLayout.hpp"

namespace haylen::ui {

class Context;

// The lines of a long document as an editor shows them: only the lines in the band that shows, and a few past each of its edges, are laid out, while the heights of the other lines are estimated, so a document of any length lays out in the time of a screen of lines. A line wraps at the width of the style when the style wraps. The view keeps the measured height of every line that it laid out until an edit changes it, so the tops of the lines settle as the person scrolls. Positions are code points of the document, and points are relative to the top-left of the document.
class TextEditorView final : public text::ShownText {
  public:
    // A line that the view laid out, from the byte `begin` to the byte `end` before its line feed and from the code point `first`, at `top` below the top of the document.
    struct Line {
        std::size_t index = 0;
        std::size_t begin = 0;
        std::size_t end = 0;
        std::size_t first = 0;
        double top = 0.0;
        float height = 0.0F;
        std::string text;
        std::u32string codePoints;
        std::shared_ptr<const text::Layout> shaped;
        std::optional<TextFieldLayout> layout;
    };

    // Lines that the view hides, as a fold does, from `first` to `last`.
    struct Hidden {
        std::size_t first = 0;
        std::size_t last = 0;

        friend bool operator==(const Hidden&, const Hidden&) = default;
    };

    // Rows of space above a line that the view leaves empty, such as the room where a comparison shows the lines that only the other document holds. A gap of the line after the last one is room below the last line.
    struct Gap {
        std::size_t line = 0;
        std::size_t rows = 0;

        friend bool operator==(const Gap&, const Gap&) = default;
    };

    // Lays out the text of one line of the document with the style of the view, as plain text in the font of the editor or with the styles of each line of a rich text editor.
    class Shaper {
      public:
        Shaper() = default;
        Shaper(const Shaper&) = delete;
        Shaper& operator=(const Shaper&) = delete;
        virtual ~Shaper() = default;

        // Whether a line keeps its layout as long as the document, the font and what the UI lays out with stay, which styles of the lines that change apart from the document break.
        [[nodiscard]] virtual bool keepsLines() const noexcept = 0;

        [[nodiscard]] virtual std::shared_ptr<const text::Layout> shapeLine(Context& context, std::size_t line, std::string_view text, const text::Style& style) = 0;
    };

    TextEditorView() = default;
    TextEditorView(const TextEditorView&) = delete;
    TextEditorView& operator=(const TextEditorView&) = delete;

    // Lays out the lines of the document through the shaper in the style that shows from `top` for `height`, with a page and a few lines past each edge, and estimates the lines it does not lay out at the height of a line of the font. Another font, size or width of the lines estimates every height again. The lines stay as they are, at no cost, while nothing that they depend on changed. Throws `std::logic_error` for a document whose count of lines differs from the one that the view keeps the heights of, which a document that replaced the one shown without `reset` has.
    void update(Context& context, Shaper& shaper, const text::Document& document, Theme::Font font, const text::Style& style, double top, float height);

    // Keeps the heights of the lines that changes of the document of the last update leave alone, for the edited document that the changes make.
    void edit(const text::ChangeSet& changes, const text::Document& edited);

    // Forgets every measured height, as a document that replaces the one shown does.
    void reset();

    // Hides the ranges of lines, sorted and apart, from the next update, which takes them no height and lays none of them out. The ranges count the lines of the document after the changes that `edit` took.
    void setHidden(std::span<const Hidden> ranges);

    // Leaves the gaps, sorted by their lines, from the next update, whose lines take the space of their rows above their text. The gaps count the lines of the document that the next update shows.
    void setGaps(std::span<const Gap> value);

    // A number that changes each time the view lays its lines out again.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision;
    }

    // The height of one row of a gap, which is the height of a line of the font.
    [[nodiscard]] float getRowHeight() const noexcept {
        return heights.getEstimate();
    }

    // The line itself when it shows, or the nearest line after it or before it that shows.
    [[nodiscard]] std::size_t findShown(std::size_t line, bool down) const noexcept;

    [[nodiscard]] double getHeight() const noexcept {
        return heights.getTotal();
    }

    // The width of the widest line that the view laid out.
    [[nodiscard]] float getWidth() const noexcept {
        return widest;
    }

    [[nodiscard]] std::span<const Line> getLines() const noexcept {
        return {lines.data(), count};
    }

    // The line that holds a distance from the top, and the distance from the top to a line.
    [[nodiscard]] std::size_t findLine(double top) const;
    [[nodiscard]] double getTop(std::size_t line) const;

    [[nodiscard]] math::Rect2D getCaretBox(text::CaretPlace place) const override;
    [[nodiscard]] text::CaretPlace hitTest(math::Vec2 point) const override;
    [[nodiscard]] text::CaretPlace moveAcross(text::CaretPlace place, bool right) const override;
    [[nodiscard]] text::CaretPlace moveAlong(text::CaretPlace place, bool down, float x) const override;
    [[nodiscard]] text::CaretPlace getRowEdge(text::CaretPlace place, bool end) const override;

    // Writes the lines that the view laid out as screen readers move through them, one under the other, into a text and runs whose storage the caller reuses, with the selection from the position `selectionStart` to `selectionEnd`, whose ends stand at the first or the last character of the lines where they lie outside them.
    void describe(std::size_t selectionStart, std::size_t selectionEnd, std::string& value, platform::AccessibilityElement::TextRuns& runs) const;

    // Returns the position where the character at `character` of the lines that `describe` writes starts, or the end of the last line past the last one.
    [[nodiscard]] std::size_t findCharacter(std::size_t character) const;

    // Appends the boxes that a selection covers on the lines that the view laid out to storage that the caller reuses.
    void getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect2D>& boxes) const;

  private:
    // The view lays out a page and this many lines past each edge of the band that shows, so a caret that moves a line or a page off the band finds its line laid out.
    static constexpr std::size_t kMargin = 8;

    [[nodiscard]] const Line* findLaid(std::size_t line) const noexcept;

    // The place in the layout of the line that holds it.
    [[nodiscard]] static text::CaretPlace getLocal(const Line& line, text::CaretPlace place) noexcept;

    [[nodiscard]] const Hidden* findHidden(std::size_t line) const noexcept;
    [[nodiscard]] std::size_t findGap(std::size_t line) const noexcept;

    // Whether the lines laid out last still show the document from the same place.
    [[nodiscard]] bool isSettled(const Context& context, const Shaper& shaper, const text::Document& shown, Theme::Font font, const text::Style& style, double top, float height) const;

    // Gives the hidden lines that the heights hold their estimated height and the lines to hide no height.
    void applyHidden(float estimate);
    [[nodiscard]] std::size_t getLineOf(std::size_t position) const;
    [[nodiscard]] std::size_t getLineStart(std::size_t line) const;
    [[nodiscard]] std::size_t getLineEnd(std::size_t line) const;
    [[nodiscard]] static bool isRightToLeft(const Line& line) noexcept;

    // The position on a line nearest to a distance across it, through its layout when the view laid it out and by its columns otherwise.
    [[nodiscard]] text::CaretPlace findOnLine(std::size_t line, float x, bool fromBottom) const;

    text::Document document;
    text::LineHeights heights;
    std::vector<Line> lines;
    std::size_t count = 0;
    float widest = 0.0F;

    // The lines to hide, the lines that the heights hide now and the gaps above the lines.
    std::vector<Hidden> hidden;
    std::vector<Hidden> applied;
    std::vector<Gap> gaps;

    // What the heights were measured with, which another font, size or width estimates again.
    Theme::Font measuredFont = Theme::Font::Body;
    float measuredSize = 0.0F;
    float measuredWidth = 0.0F;
    bool measured = false;

    // What the lines were laid out for last, and whether nothing changed them since.
    LayoutEnvironment environment;
    double laidTop = 0.0;
    float laidHeight = 0.0F;
    bool settled = false;
    std::uint64_t revision = 0;
};

} // namespace haylen::ui
