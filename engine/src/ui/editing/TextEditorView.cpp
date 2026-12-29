#include "ui/editing/TextEditorView.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <stdexcept>
#include <string_view>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Layout.hpp"
#include "ui/Typography.hpp"
#include "ui/editing/ReaderText.hpp"

namespace haylen::ui {

void TextEditorView::reset() {
    heights = text::LineHeights();
    measured = false;
    count = 0;
    applied.clear();
    settled = false;
}

void TextEditorView::setHidden(std::span<const Hidden> ranges) {
    if (!std::ranges::equal(ranges, hidden)) {
        hidden.assign(ranges.begin(), ranges.end());
        settled = false;
    }
}

void TextEditorView::applyHidden(float estimate) {
    if (applied == hidden) {
        return;
    }

    for (const Hidden& range : applied) {
        for (std::size_t line = range.first; line <= range.last && line < heights.size(); ++line) {
            heights.set(line, estimate);
        }
    }

    for (const Hidden& range : hidden) {
        for (std::size_t line = range.first; line <= range.last && line < heights.size(); ++line) {
            heights.set(line, 0.0F);
        }
    }

    applied.assign(hidden.begin(), hidden.end());
}

void TextEditorView::setGaps(std::span<const Gap> value) {
    if (!std::ranges::equal(value, gaps)) {
        gaps.assign(value.begin(), value.end());
        settled = false;
    }
}

std::size_t TextEditorView::findGap(std::size_t line) const noexcept {
    const auto found = std::ranges::lower_bound(gaps, line, {}, &Gap::line);
    return found != gaps.end() && found->line == line ? found->rows : 0;
}

const TextEditorView::Hidden* TextEditorView::findHidden(std::size_t line) const noexcept {
    const auto found = std::ranges::upper_bound(hidden, line, {}, &Hidden::first);
    if (found == hidden.begin() || std::prev(found)->last < line) {
        return nullptr;
    }

    return &*std::prev(found);
}

std::size_t TextEditorView::findShown(std::size_t line, bool down) const noexcept {
    const Hidden* range = findHidden(line);
    if (range == nullptr) {
        return line;
    }

    if (down && range->last + 1 < document.getLineCount()) {
        return range->last + 1;
    }

    return range->first > 0 ? range->first - 1 : range->last + 1;
}

// The lines of a change replace the lines it covers in the document before it, from the last change to the first, so the lines of each change still count from the document before every change.
void TextEditorView::edit(const text::ChangeSet& changes, const text::Document& edited) {
    if (!measured) {
        return;
    }

    // A hidden range that a change reaches shows again at its estimated height, and the ranges after a change move with their lines.
    const std::vector<text::ChangeSet::Change>& list = changes.getChanges();
    for (auto change = list.rbegin(); change != list.rend(); ++change) {
        const std::size_t first = document.getLineOf(change->from);
        const std::size_t last = document.getLineOf(change->to);
        const auto added = static_cast<std::size_t>(std::ranges::count(change->text, '\n'));
        for (auto range = applied.begin(); range != applied.end();) {
            if (range->last < first) {
                ++range;
            } else if (range->first > last) {
                range->first = range->first + added - (last - first);
                range->last = range->last + added - (last - first);
                ++range;
            } else {
                for (std::size_t line = range->first; line <= range->last; ++line) {
                    heights.set(line, heights.getEstimate());
                }

                range = applied.erase(range);
            }
        }

        heights.splice(first, last - first + 1, added + 1);
    }

    document = edited;
    count = 0;
    settled = false;
}

// The style comes from the theme and the language of the UI, whose changes the environment tells, besides its size and its width. A line whose font still arrives lays out again until it came.
bool TextEditorView::isSettled(const Context& context, const Shaper& shaper, const text::Document& shown, Theme::Font font, const text::Style& style, double top, float height) const {
    const bool same = settled && shaper.keepsLines() && document.isCopyOf(shown) && top == laidTop && height == laidHeight;
    return same && font == measuredFont && style.size == measuredSize && (style.wrap ? style.maxWidth : 0.0F) == measuredWidth && environment == LayoutEnvironment::read(context);
}

void TextEditorView::update(Context& context, Shaper& shaper, const text::Document& shown, Theme::Font font, const text::Style& style, double top, float height) {
    if (isSettled(context, shaper, shown, font, style, top, height)) {
        return;
    }

    const float estimate = Typography::getLineHeight(context, font);
    const float width = style.wrap ? style.maxWidth : 0.0F;
    const bool remeasured = measured && (font != measuredFont || style.size != measuredSize || width != measuredWidth);
    if (!measured || remeasured) {
        heights = text::LineHeights(estimate, shown.getLineCount());
        measuredFont = font;
        measuredSize = style.size;
        measuredWidth = width;
        measured = true;
        applied.clear();
    } else if (heights.size() != shown.getLineCount()) {
        throw std::logic_error(std::format("The editor shows a document of {} lines while it keeps the heights of {} lines.", shown.getLineCount(), heights.size()));
    }

    heights.setEstimate(estimate);
    document = shown;
    applyHidden(estimate);

    // The view lays out a page past each edge of the band, so a caret that moves by a line or a page finds its line laid out, and every line takes its measured height before the line after it takes its top.
    const std::size_t lineCount = document.getLineCount();
    const std::size_t shownFirst = heights.findLine(std::max(0.0, top - static_cast<double>(height)));
    std::size_t line = shownFirst > kMargin ? shownFirst - kMargin : 0;
    double lineTop = heights.getTop(line);
    const double bottom = top + static_cast<double>(height) * 2.0;
    std::size_t past = 0;
    count = 0;
    widest = 0.0F;
    while (line < lineCount && past <= kMargin) {
        if (const Hidden* range = findHidden(line)) {
            line = range->last + 1;
            continue;
        }

        if (count == lines.size()) {
            lines.emplace_back();
        }

        Line& laid = lines[count];
        laid.index = line;
        laid.begin = document.getLineStart(line);
        laid.end = document.getLineEnd(line);
        laid.first = document.convert(laid.begin, text::Document::Unit::Byte, text::Document::Unit::CodePoint);
        const float above = static_cast<float>(findGap(line)) * estimate;
        laid.top = lineTop + above;
        laid.text.clear();
        document.appendText(laid.begin, laid.end, laid.text);
        core::Utf8::decode(laid.text, laid.codePoints);
        laid.layout.reset();
        laid.shaped = shaper.shapeLine(context, line, laid.text, style);

        const text::Layout& shaped = *laid.shaped;
        laid.height = shaped.lines.empty() ? std::max(shaped.size.y, estimate) : std::max(shaped.size.y, shaped.lines.back().box.getBottom());
        widest = std::max(widest, shaped.size.x);
        const float below = line + 1 == lineCount ? static_cast<float>(findGap(lineCount)) * estimate : 0.0F;
        const float band = above + laid.height + below;
        heights.set(line, band);

        lineTop += band;
        past += lineTop > bottom ? 1 : 0;
        ++line;
        ++count;
    }

    // The layouts read the code points of their lines, whose storage stays where it is until the next update.
    settled = true;
    for (std::size_t index = 0; index < count; ++index) {
        Line& laid = lines[index];
        laid.layout.emplace(laid.shaped, laid.codePoints);
        settled = settled && !laid.shaped->waitingForFonts && !laid.shaped->waitingForImages;
    }

    environment = LayoutEnvironment::read(context);
    laidTop = top;
    laidHeight = height;
    ++revision;
}

std::size_t TextEditorView::findLine(double top) const {
    return heights.findLine(std::max(0.0, top));
}

double TextEditorView::getTop(std::size_t line) const {
    return heights.getTop(line);
}

// The laid lines skip the hidden ones, so a line is found by its index among them.
const TextEditorView::Line* TextEditorView::findLaid(std::size_t line) const noexcept {
    const std::span<const Line> laid = getLines();
    const auto found = std::ranges::lower_bound(laid, line, {}, &Line::index);
    return found != laid.end() && found->index == line ? &*found : nullptr;
}

std::size_t TextEditorView::getLineOf(std::size_t position) const {
    const std::size_t clamped = std::min(position, document.count(text::Document::Unit::CodePoint));
    return document.getLineOf(document.convert(clamped, text::Document::Unit::CodePoint, text::Document::Unit::Byte));
}

std::size_t TextEditorView::getLineStart(std::size_t line) const {
    return document.convert(document.getLineStart(line), text::Document::Unit::Byte, text::Document::Unit::CodePoint);
}

std::size_t TextEditorView::getLineEnd(std::size_t line) const {
    return document.convert(document.getLineEnd(line), text::Document::Unit::Byte, text::Document::Unit::CodePoint);
}

bool TextEditorView::isRightToLeft(const Line& line) noexcept {
    const text::Layout& laid = line.layout->getLayout();
    return !laid.lines.empty() && laid.lines.front().rightToLeft;
}

text::CaretPlace TextEditorView::getLocal(const Line& line, text::CaretPlace place) noexcept {
    return {.position = std::min(place.position - line.first, line.codePoints.size()), .endsRow = place.endsRow};
}

// A line that the view did not lay out shows its caret at its start edge, one estimated line high.
math::Rect2D TextEditorView::getCaretBox(text::CaretPlace place) const {
    const std::size_t line = getLineOf(place.position);
    if (const Line* laid = findLaid(line)) {
        return laid->layout->getCaret(getLocal(*laid, place)).translated({0.0F, static_cast<float>(laid->top)});
    }

    return {0.0F, static_cast<float>(heights.getTop(line)), 1.0F, heights.get(line)};
}

// A point above the document hits its first line and a point below it the last one.
text::CaretPlace TextEditorView::hitTest(math::Vec2 point) const {
    const std::size_t line = findLine(point.y);
    if (const Line* laid = findLaid(line)) {
        return laid->layout->hitTest({point.x, point.y - static_cast<float>(laid->top)}).shifted(laid->first);
    }

    return findOnLine(line, point.x, false);
}

text::CaretPlace TextEditorView::moveAcross(text::CaretPlace place, bool right) const {
    const std::size_t position = place.position;
    const std::size_t line = getLineOf(position);
    const Line* laid = findLaid(line);
    if (laid != nullptr) {
        const text::CaretPlace local = getLocal(*laid, place);
        const text::CaretPlace moved = laid->layout->moveAcross(local, right);
        if (moved != local) {
            return moved.shifted(laid->first);
        }
    }

    const bool forward = laid != nullptr ? right != isRightToLeft(*laid) : right;
    const std::size_t end = getLineEnd(line);
    if (laid == nullptr && forward && position < end) {
        return {.position = position + 1};
    }

    if (laid == nullptr && !forward && position > getLineStart(line)) {
        return {.position = position - 1};
    }

    if (forward && line + 1 < document.getLineCount()) {
        return {.position = getLineStart(findShown(line + 1, true))};
    }

    if (!forward && line > 0) {
        return {.position = getLineEnd(findShown(line - 1, false))};
    }

    return place;
}

// The caret leaves the first or the last row of a wrapped line for the nearest row of the line next to it.
text::CaretPlace TextEditorView::moveAlong(text::CaretPlace place, bool down, float x) const {
    const std::size_t line = getLineOf(place.position);
    const math::Rect2D caret = getCaretBox(place);
    if (const Line* laid = findLaid(line)) {
        const text::Layout& layout = laid->layout->getLayout();
        const float shownY = caret.y - static_cast<float>(laid->top);
        const bool firstRow = layout.lines.empty() || shownY <= layout.lines.front().box.y + 0.5F;
        const bool lastRow = layout.lines.empty() || shownY >= layout.lines.back().box.y - 0.5F;
        if ((down && !lastRow) || (!down && !firstRow)) {
            return laid->layout->moveAlong(getLocal(*laid, place), down, x).shifted(laid->first);
        }
    }

    if (down && line + 1 >= document.getLineCount()) {
        return {.position = document.count(text::Document::Unit::CodePoint)};
    }

    if (!down && line == 0) {
        return {};
    }

    return findOnLine(findShown(down ? line + 1 : line - 1, down), x, !down);
}

text::CaretPlace TextEditorView::getRowEdge(text::CaretPlace place, bool end) const {
    const std::size_t line = getLineOf(place.position);
    if (const Line* laid = findLaid(line)) {
        return laid->layout->getRowEdge(getLocal(*laid, place), end).shifted(laid->first);
    }

    return {.position = end ? getLineEnd(line) : getLineStart(line)};
}

// A line that the view did not lay out, which only a jump of the caret past the pages around the band reaches, takes the caret at its start.
text::CaretPlace TextEditorView::findOnLine(std::size_t line, float x, bool fromBottom) const {
    if (const Line* laid = findLaid(line)) {
        const float y = fromBottom ? laid->height - 0.5F : 0.5F;
        return laid->layout->hitTest({x, y}).shifted(laid->first);
    }

    return {.position = getLineStart(line)};
}

void TextEditorView::describe(std::size_t selectionStart, std::size_t selectionEnd, std::string& value, platform::AccessibilityElement::TextRuns& runs) const {
    value.clear();
    ReaderText reader(runs, selectionStart, selectionEnd);
    for (const Line& line : getLines()) {
        if (&line != lines.data()) {
            value.push_back('\n');
            reader.addBreak(line.first - 1);
        }

        value.append(line.text);
        reader.addParagraph(line.layout->getLayout(), line.text, line.first);
    }

    reader.finish();
}

// A screen reader asks for a place seldom, so the characters count again instead of staying from the frame that the reader saw.
std::size_t TextEditorView::findCharacter(std::size_t character) const {
    std::string value;
    platform::AccessibilityElement::TextRuns runs;
    describe(0, 0, value, runs);

    std::size_t bytes = ReaderText::countBytes(runs, character);
    std::size_t position = 0;
    for (const Line& line : getLines()) {
        position = line.first + core::Utf8::countCodePoints(std::string_view(line.text).substr(0, std::min(bytes, line.text.size())));
        if (bytes <= line.text.size()) {
            break;
        }

        bytes -= line.text.size() + 1;
    }

    return position;
}

void TextEditorView::getSelection(std::size_t begin, std::size_t end, std::vector<math::Rect2D>& boxes) const {
    for (std::size_t index = 0; index < count; ++index) {
        const Line& laid = lines[index];
        const std::size_t last = laid.first + laid.codePoints.size();
        if (last < begin || laid.first > end) {
            continue;
        }

        const std::size_t first = boxes.size();
        const std::size_t from = std::max(begin, laid.first) - laid.first;
        const std::size_t to = std::min(end, last) - laid.first;
        laid.layout->getSelection(from, to, boxes);
        for (std::size_t box = first; box < boxes.size(); ++box) {
            boxes[box] = boxes[box].translated({0.0F, static_cast<float>(laid.top)});
        }
    }
}

} // namespace haylen::ui
