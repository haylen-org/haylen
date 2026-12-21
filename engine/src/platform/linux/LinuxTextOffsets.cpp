#include "platform/linux/LinuxTextOffsets.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>

#include "haylen/core/Utf8.hpp"
#include "platform/AccessibilityText.hpp"

namespace haylen::platform {

LinuxTextOffsets::LinuxTextOffsets(const AccessibilityElement& element) {
    if (element.text.graphemes.empty()) {
        return;
    }

    value = element.value;
    places = AccessibilityText::getStarts(element, AccessibilityText::Unit::CodePoint);
    length = AccessibilityText::getLength(element, AccessibilityText::Unit::CodePoint);
    bytes.reserve(element.text.graphemes.size() + 1);
    std::uint32_t byte = 0;
    for (const std::uint32_t size : element.text.graphemes) {
        bytes.push_back(byte);
        byte += size;
    }

    bytes.push_back(byte);
    wordStarts = element.text.wordStarts;
    lineStarts = element.text.lineStarts;
    selectionStart = element.text.selectionStart;
    selectionEnd = element.text.selectionEnd;
}

bool LinuxTextOffsets::hasText(const AccessibilityElement& element) noexcept {
    return !element.text.graphemes.empty() || element.can(AccessibilityElement::SetSelection) || element.can(AccessibilityElement::ReplaceText);
}

std::optional<LinuxTextOffsets::Unit> LinuxTextOffsets::fromBoundary(std::uint32_t boundary) noexcept {
    if (boundary >= kBoundaryUnits.size()) {
        return std::nullopt;
    }

    return kBoundaryUnits[boundary];
}

std::optional<LinuxTextOffsets::Unit> LinuxTextOffsets::fromGranularity(std::uint32_t granularity) noexcept {
    if (granularity >= kGranularityUnits.size()) {
        return std::nullopt;
    }

    return kGranularityUnits[granularity];
}

// Typing, deleting or pasting changes one run of characters, which the readers hear as the code points that left and the ones that took their place.
LinuxTextOffsets::Change LinuxTextOffsets::compare(const AccessibilityElement& before, const AccessibilityElement& after) {
    const LinuxTextOffsets known(before);
    const LinuxTextOffsets given(after);
    Change change;
    if (known.getCaret() != given.getCaret()) {
        change.caret = given.getCaret();
    }

    const Range selectedBefore = known.getSelection();
    const Range selectedAfter = given.getSelection();
    const bool selecting = selectedBefore.start != selectedBefore.end || selectedAfter.start != selectedAfter.end;
    change.selectionChanged = selecting && selectedBefore != selectedAfter;
    if (known.value == given.value) {
        return change;
    }

    const std::uint32_t countBefore = known.getCharacterCount();
    const std::uint32_t countAfter = given.getCharacterCount();
    std::uint32_t shared = 0;
    while (shared < countBefore && shared < countAfter && known.getCharacter(shared) == given.getCharacter(shared)) {
        ++shared;
    }

    std::uint32_t sharedAtEnd = 0;
    while (sharedAtEnd < countBefore - shared && sharedAtEnd < countAfter - shared && known.getCharacter(countBefore - 1 - sharedAtEnd) == given.getCharacter(countAfter - 1 - sharedAtEnd)) {
        ++sharedAtEnd;
    }

    if (countBefore - sharedAtEnd > shared) {
        change.removed = known.getEdit(shared, countBefore - sharedAtEnd);
    }

    if (countAfter - sharedAtEnd > shared) {
        change.inserted = given.getEdit(shared, countAfter - sharedAtEnd);
    }

    return change;
}

std::int32_t LinuxTextOffsets::getLength() const noexcept {
    return static_cast<std::int32_t>(length);
}

std::uint32_t LinuxTextOffsets::getCharacterCount() const noexcept {
    return static_cast<std::uint32_t>(places.size());
}

std::int32_t LinuxTextOffsets::getCaret() const noexcept {
    return toPlace(selectionEnd);
}

LinuxTextOffsets::Range LinuxTextOffsets::getSelection() const noexcept {
    return {.start = toPlace(selectionStart), .end = toPlace(selectionEnd)};
}

std::string LinuxTextOffsets::getText(Range range) const {
    const std::uint32_t first = std::min(static_cast<std::uint32_t>(std::max(range.start, 0)), length);
    const std::uint32_t last = clampPlace(range.end);
    if (first >= last) {
        return {};
    }

    const std::size_t from = core::Utf8::getOffset(value, first);
    const std::size_t to = core::Utf8::getOffset(value, last);
    return value.substr(from, to - from);
}

LinuxTextOffsets::Range LinuxTextOffsets::getRange(Unit unit, std::int32_t place, int shift) const {
    const std::uint32_t count = getCharacterCount();
    if (count == 0) {
        return {};
    }

    const std::vector<std::uint32_t> boundaries = getBoundaries(unit);
    const std::size_t units = boundaries.size() - 1;
    const std::uint32_t character = toCharacter(place);
    std::size_t holder = units;
    if (character < count) {
        const auto after = std::ranges::upper_bound(boundaries, character);
        holder = static_cast<std::size_t>(std::distance(boundaries.begin(), after)) - 1U;
    } else if (unit != Unit::Character) {
        holder = units - 1U;
    }

    const std::ptrdiff_t target = static_cast<std::ptrdiff_t>(holder) + shift;
    if (target < 0) {
        return {};
    }

    if (target >= static_cast<std::ptrdiff_t>(units)) {
        return {.start = getLength(), .end = getLength()};
    }

    const auto index = static_cast<std::size_t>(target);
    return {.start = toPlace(boundaries[index]), .end = toPlace(boundaries[index + 1U])};
}

char32_t LinuxTextOffsets::getCodePoint(std::int32_t place) const noexcept {
    if (place < 0 || static_cast<std::uint32_t>(place) >= length) {
        return 0;
    }

    std::size_t offset = core::Utf8::getOffset(value, static_cast<std::size_t>(place));
    return core::Utf8::decode(value, offset);
}

std::uint32_t LinuxTextOffsets::toCharacter(std::int32_t place) const noexcept {
    return AccessibilityText::findCharacter(places, clampPlace(place), length);
}

std::uint32_t LinuxTextOffsets::toCharacterAfter(std::int32_t place) const noexcept {
    const std::uint32_t character = toCharacter(place);
    const bool inside = character < places.size() && places[character] < clampPlace(place);
    return inside ? character + 1U : character;
}

std::int32_t LinuxTextOffsets::toPlace(std::uint32_t character) const noexcept {
    return static_cast<std::int32_t>(character < places.size() ? places[character] : length);
}

// A negative place stands for the end of the text, as the end of a range of AT-SPI does.
std::uint32_t LinuxTextOffsets::clampPlace(std::int32_t place) const noexcept {
    if (place < 0) {
        return length;
    }

    return std::min(static_cast<std::uint32_t>(place), length);
}

std::string_view LinuxTextOffsets::getCharacter(std::uint32_t character) const noexcept {
    return std::string_view(value).substr(bytes[character], bytes[character + 1U] - bytes[character]);
}

// The breaks of a line that end a paragraph, with the paragraph separator of Unicode.
bool LinuxTextOffsets::isBreak(std::uint32_t character) const noexcept {
    const std::string_view text = getCharacter(character);
    return text == "\n" || text == "\r\n" || text == "\r" || text == "\xE2\x80\xA9";
}

// The characters where the units start, from the start of the text to its end, so each unit runs from one boundary to the next.
std::vector<std::uint32_t> LinuxTextOffsets::getBoundaries(Unit unit) const {
    const std::uint32_t count = getCharacterCount();
    std::vector<std::uint32_t> boundaries{0};
    switch (unit) {
    case Unit::Character:
        for (std::uint32_t character = 1; character < count; ++character) {
            boundaries.push_back(character);
        }
        break;
    case Unit::Word:
        boundaries.insert(boundaries.end(), wordStarts.begin(), wordStarts.end());
        break;
    case Unit::Line:
        boundaries.insert(boundaries.end(), lineStarts.begin(), lineStarts.end());
        break;
    case Unit::Paragraph:
        for (std::uint32_t character = 0; character + 1U < count; ++character) {
            if (isBreak(character)) {
                boundaries.push_back(character + 1U);
            }
        }
        break;
    case Unit::Sentence:
        break;
    }

    boundaries.push_back(count);
    const auto repeated = std::ranges::unique(boundaries);
    boundaries.erase(repeated.begin(), repeated.end());
    return boundaries;
}

LinuxTextOffsets::Edit LinuxTextOffsets::getEdit(std::uint32_t first, std::uint32_t last) const {
    const Range range{.start = toPlace(first), .end = toPlace(last)};
    return {.start = range.start, .length = range.end - range.start, .text = getText(range)};
}

} // namespace haylen::platform
