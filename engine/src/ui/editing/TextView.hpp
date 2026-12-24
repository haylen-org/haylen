#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Style.hpp"
#include "text/CaretPlace.hpp"
#include "text/ShownText.hpp"
#include "ui/editing/TextFieldLayout.hpp"

namespace haylen::ui {

class Context;

// The text of a field as it shows: one layout for each paragraph of its document, stacked from the top, where a secret shows one bullet for each character so positions stay the same. It finds the carets of a position, splits the caret where the direction of the text changes, hit tests points, moves the caret on screen across paragraphs and finds the boxes of a selection. Positions are code points of the document, and points are relative to the top-left of the text block.
class TextView final : public text::ShownText {
  public:
    // The caret where the next character goes, and where the direction of the text changes the second caret at the end of the character before it.
    struct Caret {
        math::Rect2D main;
        std::optional<math::Rect2D> split{};
    };

    // Where a paragraph lies in the text as it shows: from the byte `begin` to the byte `end` of `getShown`, at `top` below the top of the text block.
    struct Block {
        std::size_t begin = 0;
        std::size_t end = 0;
        float top = 0.0F;

        [[nodiscard]] bool operator==(const Block&) const noexcept = default;
    };

    // Lays the document out again in the style, or the bullets of a secret. The layouts of paragraphs whose text and style stay come from the cache of the text of the UI, so the caller lays the view out whenever the text, the style or the width changed.
    void update(Context& context, const text::Document& document, const text::Style& style, bool secret);

    [[nodiscard]] bool empty() const noexcept {
        return codePoints.empty();
    }
    [[nodiscard]] math::Vec2 getSize() const noexcept {
        return size;
    }

    // The text as it shows, which is the bullets of a secret, and the count of its code points.
    [[nodiscard]] std::string_view getShown() const noexcept {
        return shown;
    }
    [[nodiscard]] std::size_t getLength() const noexcept {
        return codePoints.size();
    }

    // Writes the blocks of the paragraphs into storage that the caller reuses.
    void getBlocks(std::vector<Block>& blocks) const;

    // The direction of the first paragraph, which places a field of one line from the side its text starts.
    [[nodiscard]] bool isRightToLeft() const noexcept;

    [[nodiscard]] Caret getCaret(text::CaretPlace place) const;
    [[nodiscard]] math::Rect2D getCaretBox(text::CaretPlace place) const override {
        return getCaret(place).main;
    }
    [[nodiscard]] text::CaretPlace hitTest(math::Vec2 point) const override;
    [[nodiscard]] text::CaretPlace moveAcross(text::CaretPlace place, bool right) const override;

    // The line above or below is in the paragraph before or after when the line is the first or the last of its paragraph.
    [[nodiscard]] text::CaretPlace moveAlong(text::CaretPlace place, bool down, float x) const override;
    [[nodiscard]] text::CaretPlace getRowEdge(text::CaretPlace place, bool end) const override;

    // Appends the boxes a selection covers to storage that the caller reuses.
    void getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect2D>& boxes) const;

    // Writes the text as screen readers move through it into runs whose storage the caller reuses, with the selection from the position `selectionStart` to `selectionEnd` counted in its characters.
    void describeRuns(std::size_t selectionStart, std::size_t selectionEnd, platform::AccessibilityElement::TextRuns& runs) const;

    // Returns the position where the character of the runs at `character` starts, or the end of the text past the last one.
    [[nodiscard]] std::size_t findCharacter(const platform::AccessibilityElement::TextRuns& runs, std::size_t character) const;

  private:
    // A paragraph, from the code point where it starts to the one where its line feed stands, and the top of its block.
    struct Paragraph {
        TextFieldLayout layout;
        std::size_t begin = 0;
        std::size_t end = 0;
        std::size_t byteBegin = 0;
        std::size_t byteEnd = 0;
        float top = 0.0F;
    };

    static constexpr std::string_view kBullet = "\xE2\x80\xA2";

    [[nodiscard]] static bool isRightToLeft(const Paragraph& paragraph) noexcept;
    [[nodiscard]] std::size_t findParagraph(std::size_t position) const noexcept;

    // The place in the layout of the paragraph that holds it.
    [[nodiscard]] static text::CaretPlace getLocal(const Paragraph& paragraph, text::CaretPlace place) noexcept;

    std::string shown;
    std::u32string codePoints;
    std::vector<Paragraph> paragraphs;
    math::Vec2 size{};
};

} // namespace haylen::ui
