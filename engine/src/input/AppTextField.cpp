#include "haylen/input/AppTextField.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/text/ChangeSet.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Transaction.hpp"
#include "text/SpanDiff.hpp"

namespace haylen::input {

AppTextField::~AppTextField() {
    finish();
}

void AppTextField::edit(State state) {
    const bool backward = state.selectionBackward && state.selectionStart != state.selectionEnd;
    const bool rewritten = state.text != field.text;
    const bool changed = rewritten || state.selectionStart != field.selectionStart || state.selectionEnd != field.selectionEnd || backward != field.selectionBackward;
    if (changed) {
        ++field.revision;
    }

    // The app owns the text, so only what the person typed since the app wrote it last can be taken back.
    if (!editing || rewritten || state.keepsHistory != keepsHistory) {
        keepsHistory = state.keepsHistory;
        startHistory(state.text, state.selectionStart, state.selectionEnd);
    } else if (changed && !keepsHistory) {
        steps.setSelection(toSelection(state.text, state.selectionStart, state.selectionEnd));
    }

    // A native field that composes hears about its steps once the composition ends.
    if (!keepsHistory) {
        state.options.canUndo = composing ? field.options.canUndo : steps.getHistory().canUndo();
        state.options.canRedo = composing ? field.options.canRedo : steps.getHistory().canRedo();
    }

    const bool moved = state.bounds != field.bounds || state.options != field.options;
    field.text = std::move(state.text);
    field.selectionStart = state.selectionStart;
    field.selectionEnd = state.selectionEnd;
    field.selectionBackward = backward;
    field.bounds = state.bounds;
    field.caret = {state.bounds.getRight(), state.bounds.y, 0.0F, state.bounds.height};
    field.options = state.options;
    editing = true;

    if (!takenOver && (!published || changed || moved)) {
        textInput.edit(field);
        published = true;
    }
}

void AppTextField::finish() {
    if (std::exchange(editing, false)) {
        startHistory({}, 0, 0);
    }

    if (std::exchange(published, false)) {
        textInput.finish();
    }
}

void AppTextField::publishAgain() {
    if (published) {
        ++field.revision;
        textInput.edit(field);
    }
}

void AppTextField::setTakenOver(bool value) {
    if (std::exchange(takenOver, value) == value) {
        return;
    }

    published = false;
    if (!value && editing) {
        textInput.edit(field);
        published = true;
    }
}

void AppTextField::receive(const platform::TextInput::Edit& edit, double time) {
    if (edit.field != kField) {
        return;
    }

    field.text = edit.text;
    field.selectionStart = edit.selectionStart;
    field.selectionEnd = edit.selectionEnd;

    // A caret has no direction, so typing over a backward selection leaves none for the app to repeat.
    field.selectionBackward = field.selectionBackward && edit.selectionStart != edit.selectionEnd;

    if (!editing || keepsHistory) {
        return;
    }

    record(edit, time);
    if (!composing && offerHistory() && published) {
        textInput.edit(field);
    }
}

bool AppTextField::isStep(std::uint64_t id, platform::TextInput::Action action) const noexcept {
    return id == kField && !keepsHistory && (action == platform::TextInput::Action::Undo || action == platform::TextInput::Action::Redo);
}

std::optional<platform::TextInput::Edit> AppTextField::travel(platform::TextInput::Action action) {
    setComposing(false);
    const bool stepped = action == platform::TextInput::Action::Undo ? steps.undo() : steps.redo();
    if (!stepped) {
        return std::nullopt;
    }

    using Unit = text::Document::Unit;
    const text::Document& document = steps.getDocument();
    const text::Selection::Range& range = steps.getSelection().getMain();
    field.text = document.getText();
    field.selectionStart = static_cast<int>(document.convert(range.getFrom(), Unit::Byte, Unit::CodePoint));
    field.selectionEnd = static_cast<int>(document.convert(range.getTo(), Unit::Byte, Unit::CodePoint));
    field.selectionBackward = false;
    static_cast<void>(offerHistory());
    ++field.revision;
    if (published) {
        textInput.edit(field);
    }

    return platform::TextInput::Edit{.field = kField, .revision = field.revision, .text = field.text, .selectionStart = field.selectionStart, .selectionEnd = field.selectionEnd};
}

text::Selection AppTextField::toSelection(std::string_view value, int start, int end) {
    const std::size_t anchor = core::Utf8::getOffset(value, static_cast<std::size_t>(std::max(start, 0)));
    const std::size_t head = core::Utf8::getOffset(value, static_cast<std::size_t>(std::max(end, 0)));
    return text::Selection({{.anchor = anchor, .head = head}});
}

// A field whose app keeps the history has no steps here, so its text stays out of them.
void AppTextField::startHistory(std::string_view value, int selectionStart, int selectionEnd) {
    setComposing(false);
    if (keepsHistory) {
        steps.reset(text::Document());
        return;
    }

    const std::string valid = core::Utf8::toValid(value);
    steps.reset(text::Document(valid));
    steps.setSelection(toSelection(valid, selectionStart, selectionEnd));
}

// The native field reports the whole text, so the step holds only what differs from the text before.
void AppTextField::record(const platform::TextInput::Edit& edit, double time) {
    if (edit.isComposing()) {
        setComposing(true);
    }

    const std::string typed = core::Utf8::toValid(edit.text);
    text::Selection after = toSelection(typed, edit.selectionStart, edit.selectionEnd);
    const std::size_t size = steps.getDocument().size();
    text::ChangeSet::Change change = text::SpanDiff::find(steps.getDocument(), 0, size, typed);
    if (change.from != change.to || !change.text.empty()) {
        const text::Transaction::Kind kind = change.text.empty() ? text::Transaction::Kind::Deleting : text::Transaction::Kind::Typing;
        steps.apply({.changes = text::ChangeSet(size, {std::move(change)}), .selectionBefore = steps.getSelection(), .selectionAfter = std::move(after), .kind = kind, .time = time});
    } else if (after != steps.getSelection()) {
        steps.setSelection(std::move(after));
    }

    if (!edit.isComposing()) {
        setComposing(false);
    }
}

void AppTextField::setComposing(bool value) {
    if (std::exchange(composing, value) == value) {
        return;
    }

    if (value) {
        steps.getHistory().beginGroup();
    } else {
        steps.getHistory().endGroup();
    }
}

bool AppTextField::offerHistory() {
    const text::History& history = steps.getHistory();
    const bool changed = field.options.canUndo != history.canUndo() || field.options.canRedo != history.canRedo();
    field.options.canUndo = history.canUndo();
    field.options.canRedo = history.canRedo();
    return changed;
}

} // namespace haylen::input
