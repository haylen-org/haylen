#include "input/FieldEditor.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include "haylen/core/Utf8.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/text/History.hpp"
#include "haylen/text/Selection.hpp"
#include "input/EditingKeys.hpp"

namespace haylen::input {

bool FieldEditor::isHeld() const noexcept {
    return input.getEditedField() == field.id;
}

void FieldEditor::begin(platform::TextInput::Field value, bool ownerKeepsHistory) {
    field = std::move(value);
    field.revision = ++revision;
    keepsHistory = !ownerKeepsHistory;
    editing = text::Editing(toOptions(field.options));
    editing.reset(field.text);
    select();
    offerHistory();
}

void FieldEditor::follow(platform::TextInput::Field value, bool ownerKeepsHistory, bool changed, double time) {
    const bool rewritten = value.text != field.text;
    revision += changed ? 1 : 0;
    if (!ownerKeepsHistory) {
        value.options.canUndo = field.options.canUndo;
        value.options.canRedo = field.options.canRedo;
    }

    field = std::move(value);
    field.revision = revision;
    keepsHistory = !ownerKeepsHistory;
    editing.setOptions(toOptions(field.options));
    if (rewritten) {
        editing.take(field.text, static_cast<std::size_t>(std::max(field.selectionStart, 0)), static_cast<std::size_t>(std::max(field.selectionEnd, 0)), time);
    } else {
        select();
    }

    offerHistory();
}

void FieldEditor::publish() {
    input.edit(field);
}

void FieldEditor::publishAgain() {
    field.revision = ++revision;
    publish();
}

void FieldEditor::clear() {
    field.text.clear();
    editing = {};
}

// The step of a composition grows until it ends, so a native field that composes hears of its steps only then.
void FieldEditor::take(const platform::TextInput::Edit& edit, double time) {
    const bool composes = edit.isComposing();
    if (composes) {
        editing.setComposing(true);
    }

    editing.take(edit.text, static_cast<std::size_t>(std::max(edit.selectionStart, 0)), static_cast<std::size_t>(std::max(edit.selectionEnd, 0)), time);
    if (!composes) {
        editing.setComposing(false);
    }

    const text::Selection::Range& range = editing.getSelection().getMain();
    field.text = edit.text;
    field.selectionStart = edit.selectionStart;
    field.selectionEnd = edit.selectionEnd;
    field.selectionBackward = range.head < range.anchor;
    if (offerHistory() && isHeld()) {
        publish();
    }
}

FieldAnswer FieldEditor::act(platform::TextInput::Action action, double time) {
    using Action = platform::TextInput::Action;
    const bool steps = action == Action::Undo || action == Action::Redo;
    if (!steps || !keepsHistory) {
        return {.taken = true, .action = action};
    }

    return answer(editing.run(action == Action::Undo ? text::Editing::Command::Undo : text::Editing::Command::Redo, false, {.time = time}));
}

// Characters below the space and delete are no text, such as the control characters that some systems report next to the keys that type them. A native field types its own characters, while the ones that the app posts never reach it.
FieldAnswer FieldEditor::type(char32_t character, bool posted, double time) {
    if ((input.isNative() && !posted) || character < U' ' || character == U'\x7F') {
        return {};
    }

    std::string typed;
    core::Utf8::append(typed, character);
    return answer(editing.insert(typed, time));
}

FieldAnswer FieldEditor::press(const Press& press, platform::System& system, double time) {
    using Command = text::Editing::Command;
    if (input.isNative() && !press.posted) {
        return {.taken = EditingKeys::isNativeKey(press.key)};
    }

    if (const std::optional<platform::TextInput::Action> action = findAction(press)) {
        const bool moves = *action == platform::TextInput::Action::PreviousChoice || *action == platform::TextInput::Action::NextChoice;
        return {.taken = true, .action = press.repeat && !moves ? std::nullopt : action};
    }

    if (press.key == Key::Enter || press.key == Key::KeypadEnter) {
        return answer(editing.insert("\n", time));
    }

    const std::optional<EditingKeys::Binding> binding = EditingKeys::find(press.key, press.modifiers, EditingKeys::getConvention(system.getInfo().os));
    if (!binding) {
        return {.taken = types(press)};
    }

    if (binding->command == Command::Undo || binding->command == Command::Redo) {
        return act(binding->command == Command::Undo ? platform::TextInput::Action::Undo : platform::TextInput::Action::Redo, time);
    }

    const std::optional<platform::TextInput::Action> move = field.options.rowMoves ? EditingKeys::toRowMove(*binding) : std::nullopt;
    if (move) {
        return {.taken = true, .action = move};
    }

    const std::string clipboard = binding->command == Command::Paste ? system.getClipboard() : std::string();
    const text::Editing::Result result = editing.run(binding->command, binding->extend, {.clipboard = clipboard, .time = time});
    if (result.copied) {
        system.setClipboard(*result.copied, {});
    }

    return answer(result);
}

text::Editing::Options FieldEditor::toOptions(const platform::TextInput::Options& options) noexcept {
    using Keyboard = platform::TextInput::Keyboard;
    return {.multiline = options.keyboard == Keyboard::Multiline, .secret = options.keyboard == Keyboard::Password, .maxLength = static_cast<std::size_t>(std::max(options.maxLength, 0))};
}

void FieldEditor::select() {
    const text::Document& document = editing.getDocument();
    const std::size_t length = document.count(Unit::CodePoint);
    const auto toByte = [&document, length](int position) { return document.convert(std::min(static_cast<std::size_t>(std::max(position, 0)), length), Unit::CodePoint, Unit::Byte); };
    const std::size_t start = toByte(field.selectionStart);
    const std::size_t end = toByte(field.selectionEnd);
    const text::Selection::Range& range = editing.getSelection().getMain();
    if (range.getFrom() == start && range.getTo() == end && !field.selectionBackward) {
        return;
    }

    static_cast<void>(editing.select(field.selectionBackward ? text::Selection({{.anchor = end, .head = start}}) : text::Selection({{.anchor = start, .head = end}})));
}

// A key that types brings its character beside it, while one that is held with a modifier of a shortcut stays with the app. Control and Alt together are the AltGr of many layouts, which types.
bool FieldEditor::types(const Press& press) noexcept {
    const KeyModifiers& held = press.modifiers;
    return EditingKeys::isTypingKey(press.key) && !held.super && held.control == held.alt;
}

// The keys that leave a field work by themselves, while a shortcut that holds another modifier stays with the app.
std::optional<platform::TextInput::Action> FieldEditor::findAction(const Press& press) const noexcept {
    using Action = platform::TextInput::Action;
    const KeyModifiers& held = press.modifiers;
    const bool shortcut = held.control || held.alt || held.super;
    const bool chooses = field.options.choosing && !shortcut && !held.shift;
    switch (press.key) {
    case Key::Escape:
        return Action::Cancel;
    case Key::Enter:
    case Key::KeypadEnter:
        if (chooses) {
            return Action::Choose;
        }

        return field.options.keyboard == platform::TextInput::Keyboard::Multiline ? std::nullopt : std::optional(Action::Submit);
    case Key::Tab:
        if (shortcut) {
            return std::nullopt;
        }

        if (chooses) {
            return Action::Choose;
        }

        return held.shift ? Action::Previous : Action::Next;
    case Key::Up:
        return chooses ? std::optional(Action::PreviousChoice) : std::nullopt;
    case Key::Down:
        return chooses ? std::optional(Action::NextChoice) : std::nullopt;
    default:
        return std::nullopt;
    }
}

FieldAnswer FieldEditor::answer(const text::Editing::Result& result) {
    if (!result.isChanged()) {
        return {.taken = true};
    }

    field.text = editing.getDocument().getText();
    readSelection();
    offerHistory();
    field.revision = ++revision;
    if (isHeld()) {
        publish();
    }

    return {.taken = true, .edit = platform::TextInput::Edit{.field = field.id, .revision = field.revision, .text = field.text, .selectionStart = field.selectionStart, .selectionEnd = field.selectionEnd}};
}

// The selection reaches the platform and the owner in code points, from its first to the one after its last, whichever way the person extended it.
void FieldEditor::readSelection() {
    const text::Document& document = editing.getDocument();
    const text::Selection::Range& range = editing.getSelection().getMain();
    field.selectionStart = static_cast<int>(document.convert(range.getFrom(), Unit::Byte, Unit::CodePoint));
    field.selectionEnd = static_cast<int>(document.convert(range.getTo(), Unit::Byte, Unit::CodePoint));
    field.selectionBackward = range.head < range.anchor;
}

bool FieldEditor::offerHistory() noexcept {
    const text::History& history = editing.getHistory();
    const bool offered = field.options.canUndo == history.canUndo() && field.options.canRedo == history.canRedo();
    if (offered || !keepsHistory || editing.isComposing()) {
        return false;
    }

    field.options.canUndo = history.canUndo();
    field.options.canRedo = history.canRedo();
    return true;
}

} // namespace haylen::input
