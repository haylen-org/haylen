#include "ui/TextInputSessionsService.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Utf8.hpp"
#include "haylen/platform/System.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/text/Document.hpp"
#include "haylen/text/Selection.hpp"
#include "haylen/ui/Context.hpp"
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
    if (field.id == platform::TextInput::kKeyboardField) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The field of a text input session needs an id that is not 0.");
    }

    checkSelection(field);

    core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const std::optional<Session> replaced = take();
    editing = {};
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

    // Characters below the space and delete are no text, such as the control characters that some systems report next to the keys that type them. A native field types its own characters, while the characters that the app posts never reach it.
    if (event.kind == TextEvent::Kind::Character) {
        if ((getInput().isNative() && !event.posted) || event.character < U' ' || event.character == U'\x7F') {
            return false;
        }

        std::string typed;
        core::Utf8::append(typed, event.character);
        report(editing.insert(typed, ui.getContext().getTime()));
        return true;
    }

    if (event.edit.field != session->field) {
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

// A key goes up wherever the focus went. A native field types and moves the caret itself and reports its return key, tab and escape as actions, and elsewhere and for the keys that the app posts the session edits by the keys, where escape ends the editing and return submits a field of one line.
bool TextInputSessionsService::hearKey(const KeyEvent& event) {
    const Session* session = findLiveSession();
    if (session == nullptr) {
        return false;
    }

    if (!event.down) {
        return true;
    }

    if (getInput().isNative() && !event.posted) {
        return TextEditing::isNativeKey(event.key);
    }

    if (event.key == input::Key::Escape) {
        if (!event.repeat) {
            leave(false);
        }

        return true;
    }

    const double time = ui.getContext().getTime();
    if (event.key == input::Key::Enter || event.key == input::Key::KeypadEnter) {
        if (editing.getOptions().multiline) {
            report(editing.insert("\n", time));
        } else if (!event.repeat) {
            const TextInputSessionClient client = session->client;
            client.submit();
        }

        return true;
    }

    platform::System& system = engine->getSystem();
    const std::optional<TextEditing::Binding> binding = TextEditing::findBinding(event, TextEditing::getKeys(system.getInfo().os));
    if (!binding) {
        return false;
    }

    const std::string clipboard = binding->command == TextEditing::Command::Paste ? system.getClipboard() : std::string();
    const TextEditing::Result result = editing.run(binding->command, binding->extend, {.clipboard = clipboard, .time = time});
    if (result.copied) {
        system.setClipboard(*result.copied, {});
    }

    report(result);
    return true;
}

void TextInputSessionsService::checkSelection(const platform::TextInputClient::Field& field) {
    if (field.selectionStart < 0 || field.selectionEnd < 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The selection of the field of a text input session starts and ends at code points of its text, which are never negative.");
    }
}

void TextInputSessionsService::follow(const platform::TextInputClient::Field& field) {
    platform::ContractTextInput::read(field, edited);
    platform::TextInput& input = getInput();
    input.edit(edited);
    if (input.isNative()) {
        return;
    }

    const platform::TextInput::Options& options = edited.options;
    editing.setOptions({.multiline = options.keyboard == platform::TextInput::Keyboard::Multiline, .secret = options.keyboard == platform::TextInput::Keyboard::Password, .maxLength = static_cast<std::size_t>(std::max(options.maxLength, 0))});
    editing.take(edited.text, static_cast<std::size_t>(edited.selectionStart), static_cast<std::size_t>(edited.selectionEnd), ui.getContext().getTime());
}

// The selection reaches the plugin in code points, from its first to the one after its last, whichever way the person extended it.
void TextInputSessionsService::report(const TextEditing::Result& result) {
    const Session* session = findLiveSession();
    if (session == nullptr || !result.isChanged()) {
        return;
    }

    const text::Document& document = editing.getDocument();
    const text::Selection::Range& range = editing.getSelection().getMain();
    const std::size_t start = document.convert(std::min(range.anchor, range.head), text::Document::Unit::Byte, text::Document::Unit::CodePoint);
    const std::size_t end = document.convert(std::max(range.anchor, range.head), text::Document::Unit::Byte, text::Document::Unit::CodePoint);
    const std::string text = document.getText();
    const TextInputSessionClient client = session->client;
    client.edit(text, static_cast<std::int32_t>(start), static_cast<std::int32_t>(end));
}

platform::TextInput& TextInputSessionsService::getInput() const {
    return engine->getWindow().getTextInput();
}

} // namespace haylen::ui
