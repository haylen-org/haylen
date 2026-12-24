#include "ui/editing/TextView.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <memory>
#include <string_view>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Layout.hpp"
#include "haylen/text/Segmenter.hpp"
#include "haylen/ui/Theme.hpp"
#include "ui/Typography.hpp"

namespace haylen::ui {

// The text shows as it is, or as one bullet for each of its code points, and splits into paragraphs at its line feeds, each laid out on its own below the one before it.
void TextView::update(Context& context, const text::Document& document, const text::Style& style, bool secret) {
    shown.clear();
    if (secret) {
        for (std::size_t count = document.count(text::Document::Unit::CodePoint); count > 0; --count) {
            shown += kBullet;
        }
    } else {
        document.appendText(0, document.size(), shown);
    }

    core::Utf8::decode(shown, codePoints);
    paragraphs.clear();
    size = {};

    std::size_t byteStart = 0;
    std::size_t begin = 0;
    for (std::size_t index = 0; index <= codePoints.size(); ++index) {
        if (index < codePoints.size() && codePoints[index] != U'\n') {
            continue;
        }

        const std::size_t byteEnd = byteStart + core::Utf8::getOffset(std::string_view(shown).substr(byteStart), index - begin);
        const std::string_view text = std::string_view(shown).substr(byteStart, byteEnd - byteStart);
        std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Body, text, style);
        const float height = laid->lines.empty() ? laid->size.y : std::max(laid->size.y, laid->lines.back().box.getBottom());
        const float width = laid->size.x;
        paragraphs.push_back({.layout = TextFieldLayout(std::move(laid), std::u32string_view(codePoints).substr(begin, index - begin)), .begin = begin, .end = index, .byteBegin = byteStart, .byteEnd = byteEnd, .top = size.y});
        size = {std::max(size.x, width), size.y + height};

        begin = index + 1;
        byteStart = byteEnd + 1;
    }
}

// A character of the runs starts where a character of the layout of its paragraph starts, a code point that starts none joins the character before it, and the line feed between two paragraphs is a character of its own. A word starts at a character that is no space after a space or at the start of the text, and a line starts at the character where a line of a layout starts, or after a line feed that an empty paragraph follows.
void TextView::describeRuns(std::size_t selectionStart, std::size_t selectionEnd, platform::AccessibilityElement::TextRuns& runs) const {
    constexpr std::uint32_t kUnset = std::numeric_limits<std::uint32_t>::max();
    runs.graphemes.clear();
    runs.wordStarts.clear();
    runs.lineStarts.clear();
    runs.selectionStart = kUnset;
    runs.selectionEnd = kUnset;

    std::uint32_t character = 0;
    bool afterSpace = true;
    for (const Paragraph& paragraph : paragraphs) {
        if (paragraph.begin > 0) {
            runs.selectionStart = paragraph.begin - 1 == selectionStart ? character : runs.selectionStart;
            runs.selectionEnd = paragraph.begin - 1 == selectionEnd ? character : runs.selectionEnd;
            runs.graphemes.push_back(1);
            ++character;
            afterSpace = true;
            if (paragraph.begin == paragraph.end) {
                runs.lineStarts.push_back(character);
            }
        }

        // The characters and the lines of a layout stand in reading order, so each search goes on from where the one before it stopped.
        const text::Layout& layout = paragraph.layout.getLayout();
        auto shape = layout.characters.begin();
        auto line = layout.lines.begin();
        std::size_t offset = paragraph.byteBegin;
        for (std::size_t index = paragraph.begin; index < paragraph.end; ++index) {
            const std::size_t local = index - paragraph.begin;
            const std::size_t before = offset;
            const char32_t codePoint = core::Utf8::decode(shown, offset);
            const auto bytes = static_cast<std::uint32_t>(offset - before);
            shape = std::ranges::find_if(shape, layout.characters.end(), [local](const text::Layout::Character& laid) { return laid.begin >= local; });
            line = std::ranges::find_if(line, layout.lines.end(), [local](const text::Layout::Line& laid) { return laid.begin >= local; });
            const bool starts = local == 0 || (shape != layout.characters.end() && shape->begin == local);
            const std::uint32_t current = starts ? character : character - 1;
            runs.selectionStart = index == selectionStart ? current : runs.selectionStart;
            runs.selectionEnd = index == selectionEnd ? current : runs.selectionEnd;
            if (!starts) {
                runs.graphemes.back() += bytes;
                continue;
            }

            if (line != layout.lines.end() && line->begin == local) {
                runs.lineStarts.push_back(character);
            }

            const bool space = text::Segmenter::isSpace(codePoint);
            if (!space && afterSpace) {
                runs.wordStarts.push_back(character);
            }

            afterSpace = space;
            runs.graphemes.push_back(bytes);
            ++character;
        }
    }

    // A position at the end of the text stands after its last character.
    runs.selectionStart = runs.selectionStart == kUnset ? character : runs.selectionStart;
    runs.selectionEnd = runs.selectionEnd == kUnset ? character : runs.selectionEnd;
}

std::size_t TextView::findCharacter(const platform::AccessibilityElement::TextRuns& runs, std::size_t character) const {
    std::size_t bytes = 0;
    for (std::size_t index = 0; index < std::min(character, runs.graphemes.size()); ++index) {
        bytes += runs.graphemes[index];
    }

    return core::Utf8::countCodePoints(std::string_view(shown).substr(0, std::min(bytes, shown.size())));
}

void TextView::getBlocks(std::vector<Block>& blocks) const {
    blocks.clear();
    for (const Paragraph& paragraph : paragraphs) {
        blocks.push_back({.begin = paragraph.byteBegin, .end = paragraph.byteEnd, .top = paragraph.top});
    }
}

bool TextView::isRightToLeft() const noexcept {
    return !paragraphs.empty() && isRightToLeft(paragraphs.front());
}

std::size_t TextView::findParagraph(std::size_t position) const noexcept {
    const auto found = std::ranges::find_if(paragraphs, [position](const Paragraph& paragraph) { return position <= paragraph.end; });
    return found != paragraphs.end() ? static_cast<std::size_t>(found - paragraphs.begin()) : paragraphs.size() - 1;
}

TextView::Caret TextView::getCaret(text::CaretPlace place) const {
    const Paragraph& paragraph = paragraphs[findParagraph(place.position)];
    const text::CaretPlace local = getLocal(paragraph, place);
    Caret caret{.main = paragraph.layout.getCaret(local).translated({0.0F, paragraph.top})};
    if (const std::optional<math::Rect2D> split = paragraph.layout.getSplitCaret(local)) {
        caret.split = split->translated({0.0F, paragraph.top});
    }

    return caret;
}

text::CaretPlace TextView::getLocal(const Paragraph& paragraph, text::CaretPlace place) noexcept {
    return {.position = std::min(place.position, paragraph.end) - paragraph.begin, .endsRow = place.endsRow};
}

// A point above the text hits its first paragraph and a point below it the last one.
text::CaretPlace TextView::hitTest(math::Vec2 point) const {
    for (const Paragraph& paragraph : paragraphs) {
        const float bottom = paragraph.top + paragraph.layout.getLayout().size.y;
        if (point.y < bottom || &paragraph == &paragraphs.back()) {
            return paragraph.layout.hitTest({point.x, point.y - paragraph.top}).shifted(paragraph.begin);
        }
    }

    return {};
}

text::CaretPlace TextView::moveAcross(text::CaretPlace place, bool right) const {
    const std::size_t index = findParagraph(place.position);
    const Paragraph& paragraph = paragraphs[index];
    const text::CaretPlace local = getLocal(paragraph, place);
    const text::CaretPlace moved = paragraph.layout.moveAcross(local, right);
    if (moved != local) {
        return moved.shifted(paragraph.begin);
    }

    const bool forward = right != isRightToLeft(paragraph);
    if (forward && index + 1 < paragraphs.size()) {
        return {.position = paragraphs[index + 1].begin};
    }

    if (!forward && index > 0) {
        return {.position = paragraphs[index - 1].end};
    }

    return place;
}

// The caret leaves the paragraph from its first or last line for the nearest line of the paragraph next to it.
text::CaretPlace TextView::moveAlong(text::CaretPlace place, bool down, float x) const {
    const std::size_t index = findParagraph(place.position);
    const Paragraph& paragraph = paragraphs[index];
    const text::CaretPlace local = getLocal(paragraph, place);
    const math::Rect2D caret = paragraph.layout.getCaret(local);
    const text::Layout& laid = paragraph.layout.getLayout();
    const bool firstLine = laid.lines.empty() || caret.y <= laid.lines.front().box.y + 0.5F;
    const bool lastLine = laid.lines.empty() || caret.y >= laid.lines.back().box.y - 0.5F;
    if (down && lastLine) {
        if (index + 1 >= paragraphs.size()) {
            return {.position = codePoints.size()};
        }

        const Paragraph& below = paragraphs[index + 1];
        return below.layout.hitTest({x, 0.5F}).shifted(below.begin);
    }

    if (!down && firstLine) {
        if (index == 0) {
            return {};
        }

        const Paragraph& above = paragraphs[index - 1];
        return above.layout.hitTest({x, above.layout.getLayout().size.y - 0.5F}).shifted(above.begin);
    }

    return paragraph.layout.moveAlong(local, down, x).shifted(paragraph.begin);
}

text::CaretPlace TextView::getRowEdge(text::CaretPlace place, bool end) const {
    const Paragraph& paragraph = paragraphs[findParagraph(place.position)];
    return paragraph.layout.getRowEdge(getLocal(paragraph, place), end).shifted(paragraph.begin);
}

void TextView::getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect2D>& boxes) const {
    for (const Paragraph& paragraph : paragraphs) {
        if (paragraph.end < begin || paragraph.begin > end) {
            continue;
        }

        const std::size_t first = boxes.size();
        const std::size_t from = std::max(begin, paragraph.begin) - paragraph.begin;
        const std::size_t to = std::min(end, paragraph.end) - paragraph.begin;
        paragraph.layout.getSelection(from, to, boxes);
        for (std::size_t box = first; box < boxes.size(); ++box) {
            boxes[box] = boxes[box].translated({0.0F, paragraph.top});
        }
    }
}

bool TextView::isRightToLeft(const Paragraph& paragraph) noexcept {
    const text::Layout& laid = paragraph.layout.getLayout();
    return !laid.lines.empty() && laid.lines.front().rightToLeft;
}

} // namespace haylen::ui
