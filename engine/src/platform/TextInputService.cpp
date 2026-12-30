#include "platform/TextInputService.hpp"

#include <cstddef>
#include <format>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "platform/ContractTextInput.hpp"

namespace haylen::platform {

TextInputService::TextInputService(std::function<TextInput&()> value) : find(std::move(value)) {}

bool TextInputService::isNative() noexcept {
    return find().isNative();
}

bool TextInputService::isOpenedAtEnd() noexcept {
    return find().isOpenedAtEnd();
}

void TextInputService::edit(const TextInputClient::Field& field) {
    ContractTextInput::read(field, edited);
    find().edit(edited);
}

void TextInputService::finish() noexcept {
    find().finish();
}

void TextInputService::setVisibleFields(std::span<const HaylenPlatformTextInputField> fields, float tapSlop) {
    visible.resize(fields.size());
    for (std::size_t index = 0; index < fields.size(); ++index) {
        ContractTextInput::read(TextInputClient::Field::fromC(fields[index]), visible[index]);
    }

    find().setVisibleFields(visible, tapSlop);
}

// The system tells no failure of a form that it does not keep.
void TextInputService::submitForm(std::uint64_t form) noexcept {
    find().submitForm(form);
}

void TextInputService::showEditMenu(std::uint64_t field, math::Rect2D target, std::span<const std::uint32_t> commands) {
    commandList.clear();
    for (const std::uint32_t command : commands) {
        if (command >= core::EnumNames<TextInput::EditCommand>::kNames.size()) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The edit menu lists the command {}, which is none of the commands of the contract. List \"cut\", \"copy\", \"paste\" or \"selectAll\".", command));
        }

        commandList.push_back(static_cast<TextInput::EditCommand>(command));
    }

    find().showEditMenu(field, target, commandList);
}

void TextInputService::hideEditMenu() noexcept {
    find().hideEditMenu();
}

} // namespace haylen::platform
