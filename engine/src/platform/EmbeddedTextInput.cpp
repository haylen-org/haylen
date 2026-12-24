#include "platform/EmbeddedTextInput.hpp"

#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "platform/ContractTextInput.hpp"

namespace haylen::platform {

void EmbeddedTextInput::connect(ui::TextInputSessionsClient value, core::LifetimesService& lifetimes, HaylenOwner parent) noexcept {
    sessions = value;
    owners = &lifetimes;
    owner = parent;
}

void EmbeddedTextInput::setFocused(bool value) {
    if (focused == value) {
        return;
    }

    focused = value;
    if (value) {
        begin();
    } else {
        end();
    }
}

// The surface fills the placement, so a point of the surface lands at its share of the placement.
void EmbeddedTextInput::setPlacement(const math::Rect2D& pixels, math::Vec2 surfaceSize) noexcept {
    placement = pixels;
    surface = surfaceSize;
}

// The end of the owner that the owner of the session belongs to ends the session in the app around it, which may be stopping itself.
void EmbeddedTextInput::reset() {
    handle = 0;
    sessionOwner = 0;
    field.reset();
    sessions = {};
    owners = nullptr;
    owner = 0;
}

void EmbeddedTextInput::edit(const Field& value) {
    field = value;
    if (handle != 0) {
        const Field placed = place(value);
        sessions.update(handle, ContractTextInput::write(placed));
        return;
    }

    begin();
}

void EmbeddedTextInput::finish() {
    end();
    field.reset();
}

// The plain keyboard of the window belongs to the app around the embedded app, so only a field of the embedded app begins a session.
void EmbeddedTextInput::begin() {
    if (!focused || !field || handle != 0 || !sessions.isPresent() || field->id == kKeyboardField) {
        return;
    }

    const Field placed = place(*field);
    sessionOwner = owners->create({.parent = owner});
    handle = sessions.add(ContractTextInput::write(placed), session.getClient(), sessionOwner);
}

// The end of its owner ends the session, which the app around it notices in its next frame, so ending never calls into an app around it that stops.
void EmbeddedTextInput::end() {
    if (handle == 0) {
        return;
    }

    handle = 0;
    owners->end(std::exchange(sessionOwner, 0));
}

void EmbeddedTextInput::pushAction(Action action) {
    Event event{.type = Event::Type::TextAction};
    event.textEdit.field = field->id;
    event.textAction = action;
    events.push_back(std::move(event));
}

TextInput::Field EmbeddedTextInput::place(const Field& value) const noexcept {
    Field placed = value;
    if (surface.x <= 0.0F || surface.y <= 0.0F || placement.isEmpty()) {
        return placed;
    }

    placed.bounds = toHost(value.bounds);
    placed.caret = toHost(value.caret);
    return placed;
}

math::Rect2D EmbeddedTextInput::toHost(const math::Rect2D& rect) const noexcept {
    const math::Vec2 scale{placement.width / surface.x, placement.height / surface.y};
    return {placement.x + rect.x * scale.x, placement.y + rect.y * scale.y, rect.width * scale.x, rect.height * scale.y};
}

// The edit carries the revision that the field last gave, so the embedded app takes it as the text of its field.
void EmbeddedTextInput::Session::edit(std::string_view text, std::int32_t selectionStart, std::int32_t selectionEnd) {
    if (input.handle == 0 || !input.field) {
        return;
    }

    Event event{.type = Event::Type::TextEdited};
    event.textEdit = {.field = input.field->id, .revision = input.field->revision, .text = std::string(text), .selectionStart = selectionStart, .selectionEnd = selectionEnd};
    input.events.push_back(std::move(event));
}

void EmbeddedTextInput::Session::submit() {
    if (input.handle != 0 && input.field) {
        input.pushAction(Action::Submit);
    }
}

// The app around it ended the editing, such as when the person closed the on-screen keyboard, so the field of the embedded app hears that the keyboard went away.
void EmbeddedTextInput::Session::end() {
    if (input.handle == 0) {
        return;
    }

    input.handle = 0;
    input.owners->end(std::exchange(input.sessionOwner, 0));
    if (input.field) {
        input.pushAction(Action::Dismissed);
    }
}

// The UI of the embedded app keeps the history of its field.
void EmbeddedTextInput::Session::undo() {
    if (input.handle != 0 && input.field) {
        input.pushAction(Action::Undo);
    }
}

void EmbeddedTextInput::Session::redo() {
    if (input.handle != 0 && input.field) {
        input.pushAction(Action::Redo);
    }
}

} // namespace haylen::platform
