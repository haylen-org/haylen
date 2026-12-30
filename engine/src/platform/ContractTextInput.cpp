#include "platform/ContractTextInput.hpp"

namespace haylen::platform {

bool ContractTextInput::isNative() const noexcept {
    return client.isNative();
}

bool ContractTextInput::isOpenedAtEnd() const noexcept {
    return client.isOpenedAtEnd();
}

void ContractTextInput::edit(const Field& field) {
    if (client.isPresent()) {
        client.edit(write(field));
    }
}

void ContractTextInput::finish() {
    client.finish();
}

void ContractTextInput::setVisibleFields(std::span<const Field> fields, float tapSlop) {
    if (!client.isPresent()) {
        return;
    }

    visible.clear();
    for (const Field& field : fields) {
        visible.push_back(TextInputClient::Field::toC(write(field)));
    }

    client.setVisibleFields(visible, tapSlop);
}

void ContractTextInput::submitForm(std::uint64_t form) {
    client.submitForm(form);
}

// Without a provider the system has no menu either, so the UI shows its own.
void ContractTextInput::showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) {
    static_assert(static_cast<TextInputClient::EditCommand>(EditCommand::SelectAll) == TextInputClient::EditCommand::SelectAll);
    commandList.clear();
    for (const EditCommand command : commands) {
        commandList.push_back(static_cast<std::uint32_t>(command));
    }

    client.showEditMenu(field, target, commandList);
}

void ContractTextInput::hideEditMenu() {
    client.hideEditMenu();
}

TextInputClient::Field ContractTextInput::write(const Field& value) noexcept {
    static_assert(static_cast<TextInputClient::Keyboard>(Keyboard::Password) == TextInputClient::Keyboard::Password && static_cast<TextInputClient::ReturnKey>(ReturnKey::Send) == TextInputClient::ReturnKey::Send);
    static_assert(static_cast<TextInputClient::Capitalization>(Capitalization::Characters) == TextInputClient::Capitalization::Characters && static_cast<TextInputClient::ContentType>(ContentType::Url) == TextInputClient::ContentType::Url);
    const Options& options = value.options;
    return {.id = value.id, .revision = value.revision, .text = value.text, .selectionStart = value.selectionStart, .selectionEnd = value.selectionEnd, .selectionBackward = value.selectionBackward, .bounds = value.bounds, .caret = value.caret, .keyboard = static_cast<TextInputClient::Keyboard>(options.keyboard), .returnKey = static_cast<TextInputClient::ReturnKey>(options.returnKey), .capitalization = static_cast<TextInputClient::Capitalization>(options.capitalization), .autocorrect = options.autocorrect, .maxLength = options.maxLength, .contentType = static_cast<TextInputClient::ContentType>(options.contentType), .form = value.form, .windowStart = value.windowStart, .choosing = options.choosing, .rowMoves = options.rowMoves, .canUndo = options.canUndo, .canRedo = options.canRedo};
}

// The text of the field keeps its memory, so a field that the platform reads again allocates nothing.
void ContractTextInput::read(const TextInputClient::Field& value, Field& field) {
    field.id = value.id;
    field.revision = value.revision;
    field.text.assign(value.text);
    field.selectionStart = value.selectionStart;
    field.selectionEnd = value.selectionEnd;
    field.selectionBackward = value.selectionBackward;
    field.bounds = value.bounds;
    field.caret = value.caret;
    field.options = {.keyboard = static_cast<Keyboard>(value.keyboard), .returnKey = static_cast<ReturnKey>(value.returnKey), .capitalization = static_cast<Capitalization>(value.capitalization), .autocorrect = value.autocorrect, .maxLength = value.maxLength, .contentType = static_cast<ContentType>(value.contentType), .choosing = value.choosing, .rowMoves = value.rowMoves, .canUndo = value.canUndo, .canRedo = value.canRedo};
    field.form = value.form;
    field.windowStart = value.windowStart;
}

} // namespace haylen::platform
