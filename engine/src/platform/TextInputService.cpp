#include "platform/TextInputService.hpp"

#include <cstddef>
#include <utility>

#include "platform/ContractTextInput.hpp"

namespace haylen::platform {

TextInputService::TextInputService(std::function<TextInput&()> value) : find(std::move(value)) {}

bool TextInputService::isNative() noexcept {
    return find().isNative();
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

} // namespace haylen::platform
