#include "haylen/input/AppTextField.hpp"

#include <utility>

#include "input/FieldAnswer.hpp"
#include "input/FieldEditor.hpp"

namespace haylen::input {

AppTextField::AppTextField(platform::TextInput& input) : textInput(input), editor(std::make_unique<FieldEditor>(input)) {}

AppTextField::~AppTextField() {
    finish();
}

// The event of a selection tells no direction, so an app that shows the selection back leaves the one that the person gave it.
void AppTextField::edit(State state) {
    const platform::TextInput::Field& shown = editor->getField();
    const bool rewritten = !editing || state.text != shown.text || state.keepsHistory != keepsHistory;
    const bool reselected = state.selectionStart != shown.selectionStart || state.selectionEnd != shown.selectionEnd;
    const bool kept = !rewritten && !reselected && shown.selectionBackward;
    const bool backward = state.selectionStart != state.selectionEnd && (state.selectionBackward || kept);
    const bool changed = rewritten || reselected || backward != shown.selectionBackward;
    const math::Rect2D bounds = shown.bounds;
    const platform::TextInput::Options options = shown.options;

    platform::TextInput::Field field{.id = kField, .text = std::move(state.text), .selectionStart = state.selectionStart, .selectionEnd = state.selectionEnd, .selectionBackward = backward, .bounds = state.bounds, .options = state.options};
    field.caret = {state.bounds.getRight(), state.bounds.y, 0.0F, state.bounds.height};
    keepsHistory = state.keepsHistory;
    editing = true;

    // The app owns the text, so only what the person typed since the app wrote it last can be taken back.
    if (rewritten) {
        editor->begin(std::move(field), keepsHistory);
    } else {
        // The text is the one that the field has, so nothing takes a step of the history at a time.
        editor->follow(std::move(field), keepsHistory, changed, 0.0);
    }

    const bool moved = shown.bounds != bounds || shown.options != options;
    if (!takenOver && (!published || changed || moved)) {
        editor->publish();
        published = true;
    }
}

// The field of a plugin may have taken the text input meanwhile, which goes on editing then.
void AppTextField::finish() {
    if (std::exchange(editing, false)) {
        editor->clear();
    }

    if (std::exchange(published, false) && editor->isHeld()) {
        textInput.finish();
    }
}

void AppTextField::publishAgain() {
    if (published) {
        editor->publishAgain();
    }
}

void AppTextField::setTakenOver(bool value) {
    if (std::exchange(takenOver, value) == value) {
        return;
    }

    published = false;
    if (!value && editing) {
        editor->publish();
        published = true;
    }
}

const platform::Event* AppTextField::hear(const platform::Event& event, platform::System& system, double time) {
    using Type = platform::Event::Type;
    switch (event.type) {
    case Type::TextEdited:
        if (editing && event.textEdit.field == kField) {
            editor->take(event.textEdit, time);
        }

        return &event;
    case Type::TextAction:
        return editing && event.textEdit.field == kField ? answer(event, editor->act(event.textAction, time)) : &event;
    case Type::Character:
        return isHeld() ? answer(event, editor->type(event.character, event.posted, time)) : &event;
    case Type::KeyDown:
    case Type::KeyUp:
        return hearKey(event, system, time);
    default:
        return &event;
    }
}

// The back of the platform arrives as escape and stays with the app, which a field that the person cannot leave would trap.
const platform::Event* AppTextField::hearKey(const platform::Event& event, platform::System& system, double time) {
    if (event.type == platform::Event::Type::KeyUp) {
        return std::erase(heldKeys, event.key) > 0 ? nullptr : &event;
    }

    std::erase(heldKeys, event.key);
    if (!isHeld() || event.fromBackButton) {
        return &event;
    }

    FieldAnswer made = editor->press({.key = event.key, .modifiers = event.modifiers, .repeat = event.repeat, .posted = event.posted}, system, time);
    if (made.taken) {
        heldKeys.push_back(event.key);
    }

    return answer(event, std::move(made));
}

const platform::Event* AppTextField::answer(const platform::Event& event, FieldAnswer made) {
    if (!made.taken) {
        return &event;
    }

    if (!made.edit && !made.action) {
        return nullptr;
    }

    heard = event;
    if (made.edit) {
        heard.type = platform::Event::Type::TextEdited;
        heard.textEdit = std::move(*made.edit);
        return &heard;
    }

    heard.type = platform::Event::Type::TextAction;
    heard.textEdit = {.field = kField};
    heard.textAction = *made.action;
    return &heard;
}

bool AppTextField::isHeld() const noexcept {
    return editing && published && editor->isHeld();
}

} // namespace haylen::input
