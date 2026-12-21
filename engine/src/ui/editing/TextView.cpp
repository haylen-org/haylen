#include "ui/editing/TextView.hpp"

#include <algorithm>
#include <memory>
#include <string_view>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Layout.hpp"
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

TextView::Caret TextView::getCaret(std::size_t position) const {
    const Paragraph& paragraph = paragraphs[findParagraph(position)];
    const std::size_t local = std::min(position, paragraph.end) - paragraph.begin;
    Caret caret{.main = paragraph.layout.getCaret(local).translated({0.0F, paragraph.top})};
    if (const std::optional<math::Rect> split = paragraph.layout.getSplitCaret(local)) {
        caret.split = split->translated({0.0F, paragraph.top});
    }

    return caret;
}

// A point above the text hits its first paragraph and a point below it the last one.
std::size_t TextView::hitTest(math::Vec2 point) const {
    for (const Paragraph& paragraph : paragraphs) {
        const float bottom = paragraph.top + paragraph.layout.getLayout().size.y;
        if (point.y < bottom || &paragraph == &paragraphs.back()) {
            return paragraph.begin + paragraph.layout.hitTest({point.x, point.y - paragraph.top});
        }
    }

    return 0;
}

std::size_t TextView::moveAcross(std::size_t position, bool right) const {
    const std::size_t index = findParagraph(position);
    const Paragraph& paragraph = paragraphs[index];
    const std::size_t local = std::min(position, paragraph.end) - paragraph.begin;
    const std::size_t moved = paragraph.layout.moveAcross(local, right);
    if (moved != local) {
        return paragraph.begin + moved;
    }

    const bool forward = right != isRightToLeft(paragraph);
    if (forward && index + 1 < paragraphs.size()) {
        return paragraphs[index + 1].begin;
    }

    if (!forward && index > 0) {
        return paragraphs[index - 1].end;
    }

    return position;
}

// The caret keeps its place across the line, and leaves the paragraph from its first or last line for the nearest line of the paragraph next to it.
std::size_t TextView::moveAlong(std::size_t position, bool down) const {
    const std::size_t index = findParagraph(position);
    const Paragraph& paragraph = paragraphs[index];
    const std::size_t local = std::min(position, paragraph.end) - paragraph.begin;
    const math::Rect caret = paragraph.layout.getCaret(local);
    const text::Layout& laid = paragraph.layout.getLayout();
    const bool firstLine = laid.lines.empty() || caret.y <= laid.lines.front().box.y + 0.5F;
    const bool lastLine = laid.lines.empty() || caret.y >= laid.lines.back().box.y - 0.5F;
    if (down && lastLine) {
        return index + 1 < paragraphs.size() ? paragraphs[index + 1].begin + paragraphs[index + 1].layout.hitTest({caret.x, 0.5F}) : codePoints.size();
    }

    if (!down && firstLine) {
        if (index == 0) {
            return 0;
        }

        const Paragraph& above = paragraphs[index - 1];
        return above.begin + above.layout.hitTest({caret.x, above.layout.getLayout().size.y - 0.5F});
    }

    return paragraph.begin + paragraph.layout.moveAlong(local, down);
}

void TextView::getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect>& boxes) const {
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
