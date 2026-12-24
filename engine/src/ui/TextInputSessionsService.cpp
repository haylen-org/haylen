#include "ui/TextInputSessionsService.hpp"

#include <cstdint>
#include <format>
#include <optional>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/TextEvent.hpp"
#include "platform/ContractTextInput.hpp"

namespace haylen::ui {

void TextInputSessionsService::start(core::Engine& owner, core::Lifetime lifetime) {
    engine = &owner;
    pluginLifetime = std::move(lifetime);
    listener = std::make_shared<Listener>(*this);
    editor.emplace(getInput());
}

void TextInputSessionsService::stop() {
    sessions.clear();
    current = 0;
    listener.reset();
    editor.reset();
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
    if (field.id == platform::TextInput::kKeyboardField) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The field of a text input session needs an id that is not 0.");
    }

    checkSelection(field);

    core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const std::optional<Session> replaced = take();
    given.reset();
    pluginKeepsHistory = false;
    follow(field);
    ui.addLayer(listener, pluginLifetime);
    const HaylenHandle added = sessions.add({.field = field.id, .client = session, .owner = std::move(lifetime)});
    current = added;

    // The plugin of the session before hears its end once the new one edits, so a session that it opens in answer takes the input over in its turn, and its failure is its own.
    if (replaced) {
        engine->runReporting([&replaced] { tellEnd(*replaced); });
    }

    return added;
}

void TextInputSessionsService::update(HaylenHandle session, const platform::TextInputClient::Field& field) {
    const Session* found = sessions.find(session);
    if (found == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The text input session {} ended.", session));
    }

    if (field.id != found->field) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The text input session {} edits the field {}, so it takes no field of another id.", session, found->field));
    }

    checkSelection(field);
    follow(field);
}

void TextInputSessionsService::remove(HaylenHandle session) {
    if (session != current || sessions.find(session) == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The text input session {} ended.", session));
    }

    leave(true);
}

void TextInputSessionsService::leave(bool pluginEnded) {
    const std::optional<Session> left = take();
    if (left && !pluginEnded) {
        tellEnd(*left);
    }
}

// The platform hears the end only while the field of the session still holds the input, so the end never closes the input that another field took.
std::optional<TextInputSessionsService::Session> TextInputSessionsService::take() {
    std::optional<Session> left = sessions.remove(current);
    current = 0;
    editor->clear();
    if (!left) {
        return left;
    }

    ui.removeLayer(*listener);

    platform::TextInput& input = getInput();
    if (input.getEditedField() == left->field) {
        input.finish();
    }

    return left;
}

void TextInputSessionsService::tellEnd(const Session& session) {
    if (!session.owner.isEnded()) {
        session.client.end();
    }
}

// A plugin whose owner ended may have freed what hears the editing, and the next update takes its session out.
const TextInputSessionsService::Session* TextInputSessionsService::findLiveSession() const {
    const Session* session = sessions.find(current);
    return session != nullptr && !session->owner.isEnded() ? session : nullptr;
}

bool TextInputSessionsService::hear(const TextEvent& event) {
    const Session* session = findLiveSession();
    if (session == nullptr) {
        return false;
    }

    const TextInputSessionClient client = session->client;
    const double time = ui.getContext().getTime();
    if (event.kind == TextEvent::Kind::Character) {
        const input::FieldAnswer made = editor->type(event.character, event.posted, time);
        answer(client, made);
        return made.taken;
    }

    if (event.edit.field != session->field || event.kind == TextEvent::Kind::Command) {
        return false;
    }

    if (event.kind == TextEvent::Kind::Action) {
        answer(client, editor->act(event.action, time));
        return true;
    }

    editor->take(event.edit, time);
    client.edit(event.edit.text, event.edit.selectionStart, event.edit.selectionEnd);
    return true;
}

// A key goes up wherever the focus went.
bool TextInputSessionsService::hearKey(const KeyEvent& event) {
    const Session* session = findLiveSession();
    if (session == nullptr) {
        return false;
    }

    if (!event.down) {
        return true;
    }

    const TextInputSessionClient client = session->client;
    const input::FieldAnswer made = editor->press({.key = event.key, .modifiers = event.modifiers, .repeat = event.repeat, .posted = event.posted}, engine->getSystem(), ui.getContext().getTime());
    answer(client, made);
    return made.taken;
}

// An action that neither submits nor steps through a history ends the editing, such as escape or the keyboard that the person closed.
void TextInputSessionsService::answer(const TextInputSessionClient& client, const input::FieldAnswer& made) {
    using Action = platform::TextInput::Action;
    if (made.edit) {
        client.edit(made.edit->text, made.edit->selectionStart, made.edit->selectionEnd);
        return;
    }

    if (!made.action) {
        return;
    }

    switch (*made.action) {
    case Action::Submit:
    case Action::Next:
        client.submit();
        break;
    case Action::Undo:
        client.undo();
        break;
    case Action::Redo:
        client.redo();
        break;
    default:
        leave(false);
        break;
    }
}

void TextInputSessionsService::checkSelection(const platform::TextInputClient::Field& field) {
    if (field.selectionStart < 0 || field.selectionEnd < 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The selection of the field of a text input session starts and ends at code points of its text, which are never negative.");
    }
}

// The text that a field begins with is no step to take back.
void TextInputSessionsService::follow(const platform::TextInputClient::Field& field) {
    platform::TextInput::Field value;
    platform::ContractTextInput::read(field, value);
    pluginKeepsHistory = pluginKeepsHistory || field.canUndo || field.canRedo;
    const std::optional<std::uint64_t> before = std::exchange(given, field.revision);
    if (before) {
        editor->follow(std::move(value), pluginKeepsHistory, before != given, ui.getContext().getTime());
    } else {
        editor->begin(std::move(value), pluginKeepsHistory);
    }

    editor->publish();
}

platform::TextInput& TextInputSessionsService::getInput() const {
    return engine->getWindow().getTextInput();
}

} // namespace haylen::ui
