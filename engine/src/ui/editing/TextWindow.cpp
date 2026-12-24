#include "ui/editing/TextWindow.hpp"

#include <algorithm>

#include "text/SpanDiff.hpp"

namespace haylen::ui {

// The window starts with the paragraphs of the selection and takes the paragraph before it and the one after it in turn while they fit, so the caret keeps the text around it on both sides. Paragraphs that are longer than the bound together keep the selection with as much text on each side as the bound leaves.
TextWindow TextWindow::find(const text::Document& document, std::size_t from, std::size_t to, std::size_t limit) {
    using Unit = text::Document::Unit;
    if (document.count(Unit::CodePoint) <= limit) {
        return {0, document.size()};
    }

    std::size_t firstLine = document.getLineOf(from);
    std::size_t lastLine = document.getLineOf(to);
    std::size_t start = document.getLineStart(firstLine);
    std::size_t stop = document.getLineEnd(lastLine);
    if (measure(document, start, stop) > limit) {
        const std::size_t selected = measure(document, from, to);
        const std::size_t room = selected >= limit ? 0 : limit - selected;
        const std::size_t fromPoint = document.convert(from, Unit::Byte, Unit::CodePoint);
        const std::size_t toPoint = document.convert(to, Unit::Byte, Unit::CodePoint);
        const std::size_t firstPoint = std::max(document.convert(start, Unit::Byte, Unit::CodePoint), fromPoint - std::min(fromPoint, room / 2));
        const std::size_t lastPoint = std::min(document.convert(stop, Unit::Byte, Unit::CodePoint), toPoint + (room - room / 2));
        return {document.convert(firstPoint, Unit::CodePoint, Unit::Byte), document.convert(lastPoint, Unit::CodePoint, Unit::Byte)};
    }

    bool grew = true;
    while (grew) {
        grew = false;
        if (firstLine > 0 && measure(document, document.getLineStart(firstLine - 1), stop) <= limit) {
            --firstLine;
            start = document.getLineStart(firstLine);
            grew = true;
        }

        if (lastLine + 1 < document.getLineCount() && measure(document, start, document.getLineEnd(lastLine + 1)) <= limit) {
            ++lastLine;
            stop = document.getLineEnd(lastLine);
            grew = true;
        }
    }

    return {start, stop};
}

text::ChangeSet::Change TextWindow::diff(const text::Document& document, std::string_view edited) const {
    return text::SpanDiff::find(document, begin, end, edited);
}

std::size_t TextWindow::measure(const text::Document& document, std::size_t first, std::size_t last) {
    using Unit = text::Document::Unit;
    return document.convert(last, Unit::Byte, Unit::CodePoint) - document.convert(first, Unit::Byte, Unit::CodePoint);
}

} // namespace haylen::ui
