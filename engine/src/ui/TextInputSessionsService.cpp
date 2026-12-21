#include "ui/TextInputSessionsService.hpp"

#include <format>
#include <optional>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "platform/ContractTextInput.hpp"

namespace haylen::ui {

void TextInputSessionsService::start(core::Engine& owner, core::Lifetime lifetime) {
    engine = &owner;
    pluginLifetime = std::move(lifetime);
    listener = std::make_shared<Listener>(*this);
}

void TextInputSessionsService::stop() {
    sessions.clear();
    current = 0;
    listener.reset();
    pluginLifetime = {};
}

void TextInputSessionsService::update() {
    const Session* session = sessions.find(current);
    if (session == nullptr) {
        return;
    }

    if (session->owner.isEnded()) {
        leave(true);
        return;
    }

    if (getInput().getEditedField() != session->field) {
        leave(false);
    }
}

HaylenHandle TextInputSessionsService::add(const platform::TextInputClient::Field& field, TextInputSessionClient session, HaylenOwner owner) {
    if (!session.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A text input session needs the object that hears the editing of its field.");
    }

    if (field.id == platform::TextInput::kKeyboardField) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The field of a text input session needs an id that is not 0.");
    }

    platform::TextInput& input = getInput();
    if (!input.isNative()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The text input of this platform has no native field, so a field that a plugin draws itself edits through the keys and characters of the window instead.");
    }

    core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    if (current != 0) {
        leave(false);
    }

    platform::ContractTextInput::read(field, edited);
    input.edit(edited);
    ui.addLayer(listener, pluginLifetime);
    current = sessions.add({.field = field.id, .client = session, .owner = std::move(lifetime)});
    return current;
}

void TextInputSessionsService::update(HaylenHandle session, const platform::TextInputClient::Field& field) {
    const Session* found = sessions.find(session);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The text input session {} ended.", session));
    }

    if (field.id != found->field) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The text input session {} edits the field {}, so it takes no field of another id.", session, found->field));
    }

    platform::ContractTextInput::read(field, edited);
    getInput().edit(edited);
}

void TextInputSessionsService::remove(HaylenHandle session) {
    if (session != current || sessions.find(session) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The text input session {} ended.", session));
    }

    leave(true);
}

// The platform hears the end only while the field of the session still holds the input, so the end never closes the input that another field took.
void TextInputSessionsService::leave(bool pluginEnded) {
    const std::optional<Session> left = sessions.remove(current);
    current = 0;
    if (!left) {
        return;
    }

    ui.removeLayer(*listener);

    platform::TextInput& input = getInput();
    if (input.getEditedField() == left->field) {
        input.finish();
    }

    if (!pluginEnded && !left->owner.isEnded()) {
        left->client.end();
    }
}

bool TextInputSessionsService::hear(const TextEvent& event) {
    const Session* session = sessions.find(current);
    const bool character = event.kind == TextEvent::Kind::Character;
    if (session == nullptr || character || event.edit.field != session->field) {
        return false;
    }

    const TextInputSessionClient client = session->client;
    switch (event.kind) {
    case TextEvent::Kind::Edit:
    case TextEvent::Kind::Autofill:
        client.edit(event.edit.text, event.edit.selectionStart, event.edit.selectionEnd);
        return true;
    case TextEvent::Kind::Action:
        if (event.action == platform::TextInput::Action::Submit || event.action == platform::TextInput::Action::Next) {
            client.submit();
            return true;
        }

        leave(false);
        return true;
    case TextEvent::Kind::Command:
    case TextEvent::Kind::Character:
        return false;
    }

    return false;
}

platform::TextInput& TextInputSessionsService::getInput() const {
    return engine->getWindow().getTextInput();
}

} // namespace haylen::ui
