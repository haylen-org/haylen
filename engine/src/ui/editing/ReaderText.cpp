#include "ui/editing/ReaderText.hpp"

#include <algorithm>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Segmenter.hpp"

namespace haylen::ui {

ReaderText::ReaderText(platform::AccessibilityElement::TextRuns& target, std::size_t from, std::size_t to) noexcept : runs(target), selectionStart(from), selectionEnd(to) {
    runs.graphemes.clear();
    runs.wordStarts.clear();
    runs.lineStarts.clear();
    runs.selectionStart = kUnset;
    runs.selectionEnd = kUnset;
}

void ReaderText::addBreak(std::size_t position) {
    place(position, written);
    runs.graphemes.push_back(1);
    ++written;
    afterSpace = true;
}

// The characters and the lines of a layout stand in reading order, so each search goes on from where the one before it stopped. A paragraph without text still starts a line after the line feed before it.
void ReaderText::addParagraph(const text::Layout& layout, std::string_view text, std::size_t begin) {
    if (text.empty() && written > 0) {
        runs.lineStarts.push_back(written);
    }

    auto shape = layout.characters.begin();
    auto line = layout.lines.begin();
    std::size_t offset = 0;
    for (std::size_t local = 0; offset < text.size(); ++local) {
        const std::size_t before = offset;
        const char32_t codePoint = core::Utf8::decode(text, offset);
        const auto bytes = static_cast<std::uint32_t>(offset - before);
        shape = std::ranges::find_if(shape, layout.characters.end(), [local](const text::Layout::Character& laid) { return laid.begin >= local; });
        line = std::ranges::find_if(line, layout.lines.end(), [local](const text::Layout::Line& laid) { return laid.begin >= local; });
        const bool starts = local == 0 || (shape != layout.characters.end() && shape->begin == local);
        place(begin + local, starts ? written : written - 1);
        if (!starts) {
            runs.graphemes.back() += bytes;
            continue;
        }

        if (line != layout.lines.end() && line->begin == local) {
            runs.lineStarts.push_back(written);
        }

        const bool space = text::Segmenter::isSpace(codePoint);
        if (!space && afterSpace) {
            runs.wordStarts.push_back(written);
        }

        afterSpace = space;
        runs.graphemes.push_back(bytes);
        ++written;
    }
}

void ReaderText::finish() noexcept {
    runs.selectionStart = std::min(runs.selectionStart, written);
    runs.selectionEnd = std::min(runs.selectionEnd, written);
}

std::size_t ReaderText::countBytes(const platform::AccessibilityElement::TextRuns& runs, std::size_t character) noexcept {
    std::size_t bytes = 0;
    for (std::size_t index = 0; index < std::min(character, runs.graphemes.size()); ++index) {
        bytes += runs.graphemes[index];
    }

    return bytes;
}

void ReaderText::place(std::size_t position, std::uint32_t character) noexcept {
    if (runs.selectionStart == kUnset && position >= selectionStart) {
        runs.selectionStart = character;
    }

    if (runs.selectionEnd == kUnset && position >= selectionEnd) {
        runs.selectionEnd = character;
    }
}

} // namespace haylen::ui
