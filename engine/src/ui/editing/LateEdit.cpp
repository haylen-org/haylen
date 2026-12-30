#include "ui/editing/LateEdit.hpp"

#include <algorithm>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/text/Transaction.hpp"

namespace haylen::ui {

text::Editing::Result LateEdit::apply(text::Editing& editing, const Base& base, const platform::TextInput::Edit& edit, double time) {
    using Unit = text::Document::Unit;
    const text::Document& document = editing.getDocument();
    const text::Selection::Range& range = editing.getSelection().getMain();
    const Place selection{.from = static_cast<std::ptrdiff_t>(document.convert(range.getFrom(), Unit::Byte, Unit::CodePoint)), .to = static_cast<std::ptrdiff_t>(document.convert(range.getTo(), Unit::Byte, Unit::CodePoint))};
    if (edit.text == base.text) {
        return select(editing, base, edit, selection);
    }

    const std::u32string before = core::Utf8::decode(base.text);
    const std::u32string after = core::Utf8::decode(edit.text);
    const Change change = findChange(base, edit, before, after);
    const std::optional<Place> place = findPlace(editing, base, change, selection);
    if (!place) {
        return {};
    }

    // The caret goes where the edit left it in its text, and stays with its characters when the edit corrected a text elsewhere.
    const std::string inserted = prepare(editing, *place, change.inserted);
    const auto grown = static_cast<std::ptrdiff_t>(core::Utf8::countCodePoints(inserted));
    const bool atSelection = place->from <= selection.to && place->to >= selection.from;
    const std::ptrdiff_t moved = grown - (place->to - place->from);
    std::ptrdiff_t caret = selection.to >= place->to ? selection.to + moved : selection.to;
    if (atSelection) {
        const std::ptrdiff_t inside = std::max(edit.selectionStart, edit.selectionEnd) - change.from;
        caret = place->from + std::clamp<std::ptrdiff_t>(inside, 0, grown);
    }

    const std::size_t from = document.convert(static_cast<std::size_t>(place->from), Unit::CodePoint, Unit::Byte);
    const std::size_t to = document.convert(static_cast<std::size_t>(place->to), Unit::CodePoint, Unit::Byte);
    const text::ChangeSet changes(document.size(), {{.from = from, .to = to, .text = inserted}});
    const text::Document next = changes.apply(document);
    const std::size_t head = next.convert(static_cast<std::size_t>(caret), Unit::CodePoint, Unit::Byte);
    const text::Transaction::Kind kind = inserted.empty() ? text::Transaction::Kind::Deleting : text::Transaction::Kind::Typing;
    return editing.replace(from, to, inserted, text::Selection::cursor(head), kind, time);
}

std::u32string LateEdit::findTyped(const Base& base, const platform::TextInput::Edit& edit) {
    const std::u32string before = core::Utf8::decode(base.text);
    const std::u32string after = core::Utf8::decode(edit.text);
    const Change change = findChange(base, edit, before, after);
    return change.removed.empty() ? std::u32string(change.inserted) : std::u32string();
}

LateEdit::Change LateEdit::findChange(const Base& base, const platform::TextInput::Edit& edit, std::u32string_view before, std::u32string_view after) {
    const std::size_t caret = std::min(static_cast<std::size_t>(std::max({0, edit.selectionStart, edit.selectionEnd})), after.size());
    const std::size_t behind = std::min(after.size() - caret, before.size());
    std::size_t suffix = 0;
    while (suffix < behind && before[before.size() - suffix - 1] == after[after.size() - suffix - 1]) {
        ++suffix;
    }

    const std::size_t ahead = std::min(before.size(), after.size()) - suffix;
    const std::u32string_view head = before.substr(0, ahead);
    const auto kept = static_cast<std::size_t>(std::ranges::mismatch(head, after.substr(0, ahead)).in1 - head.begin());
    std::size_t from = kept;
    std::size_t to = before.size() - suffix;

    // The text that replaced a selection may start or end as the selection did.
    const std::size_t selectedFrom = std::min(static_cast<std::size_t>(std::max(0, std::min(base.selectionStart, base.selectionEnd))), before.size());
    const std::size_t selectedTo = std::min(static_cast<std::size_t>(std::max({0, base.selectionStart, base.selectionEnd})), before.size());
    if (selectedFrom != selectedTo && from <= selectedTo && to >= selectedFrom) {
        from = std::min(from, selectedFrom);
        to = std::max(to, selectedTo);
    }

    const std::size_t end = after.size() - std::min(after.size() - from, before.size() - to);
    return {.from = static_cast<std::ptrdiff_t>(from), .to = static_cast<std::ptrdiff_t>(to), .removed = before.substr(from, to - from), .inserted = after.substr(from, end - from)};
}

std::optional<LateEdit::Place> LateEdit::findPlace(const text::Editing& editing, const Base& base, const Change& change, const Place& selection) {
    const text::Document& document = editing.getDocument();
    const auto size = static_cast<std::ptrdiff_t>(document.count(text::Document::Unit::CodePoint));
    const std::ptrdiff_t selectedFrom = std::min(base.selectionStart, base.selectionEnd);
    const std::ptrdiff_t selectedTo = std::max(base.selectionStart, base.selectionEnd);
    const Place beside{.from = std::clamp<std::ptrdiff_t>(selection.from + change.from - selectedFrom, 0, size), .to = std::clamp<std::ptrdiff_t>(selection.to + change.to - selectedTo, 0, size)};
    if (selectedFrom != selectedTo) {
        return Place{.from = std::min(beside.from, beside.to), .to = std::max(beside.from, beside.to)};
    }

    // A letter or a deletion at a caret that became a selection takes the selection, as it does in every field.
    const bool corrects = !change.removed.empty() && !change.inserted.empty();
    if (!corrects) {
        return selection.from != selection.to ? selection : beside;
    }

    // An input method corrects the word that it saw, which stands before the caret when the person typed it there, and where it was when the caret left it.
    const Place own{.from = base.windowStart + change.from, .to = base.windowStart + change.to};
    if (holds(document, beside, change.removed)) {
        return beside;
    }

    return holds(document, own, change.removed) ? std::optional(own) : std::nullopt;
}

bool LateEdit::holds(const text::Document& document, const Place& place, std::u32string_view text) {
    using Unit = text::Document::Unit;
    const auto size = static_cast<std::ptrdiff_t>(document.count(Unit::CodePoint));
    if (place.to > size || place.to - place.from != static_cast<std::ptrdiff_t>(text.size())) {
        return false;
    }

    const std::size_t from = document.convert(static_cast<std::size_t>(place.from), Unit::CodePoint, Unit::Byte);
    const std::size_t to = document.convert(static_cast<std::size_t>(place.to), Unit::CodePoint, Unit::Byte);
    return core::Utf8::decode(document.getText(from, to)) == text;
}

// The field takes no more characters than its limit leaves room for.
std::string LateEdit::prepare(text::Editing& editing, const Place& place, std::u32string_view inserted) {
    std::string encoded;
    for (const char32_t codePoint : inserted) {
        core::Utf8::append(encoded, codePoint);
    }

    const std::size_t limit = editing.getOptions().maxLength;
    if (limit == 0) {
        return editing.prepare(encoded, std::nullopt);
    }

    const std::size_t kept = editing.getDocument().count(text::Document::Unit::CodePoint) - static_cast<std::size_t>(place.to - place.from);
    return editing.prepare(encoded, limit > kept ? limit - kept : 0);
}

// A selection that moved keeps the distance of each of its ends.
text::Editing::Result LateEdit::select(text::Editing& editing, const Base& base, const platform::TextInput::Edit& edit, const Place& selection) {
    using Unit = text::Document::Unit;
    const text::Document& document = editing.getDocument();
    const auto size = static_cast<std::ptrdiff_t>(document.count(Unit::CodePoint));
    const std::ptrdiff_t movedFrom = std::min(edit.selectionStart, edit.selectionEnd) - std::min(base.selectionStart, base.selectionEnd);
    const std::ptrdiff_t movedTo = std::max(edit.selectionStart, edit.selectionEnd) - std::max(base.selectionStart, base.selectionEnd);
    if (movedFrom == 0 && movedTo == 0) {
        return {};
    }

    const std::ptrdiff_t from = std::clamp<std::ptrdiff_t>(selection.from + movedFrom, 0, size);
    const std::ptrdiff_t to = std::clamp<std::ptrdiff_t>(selection.to + movedTo, 0, size);
    const std::size_t start = document.convert(static_cast<std::size_t>(std::min(from, to)), Unit::CodePoint, Unit::Byte);
    const std::size_t end = document.convert(static_cast<std::size_t>(std::max(from, to)), Unit::CodePoint, Unit::Byte);
    const text::Selection::Range& range = editing.getSelection().getMain();
    const bool backward = range.empty() ? movedFrom < 0 : range.head < range.anchor;
    return editing.select(text::Selection({{.anchor = backward ? end : start, .head = backward ? start : end}}));
}

} // namespace haylen::ui
