#pragma once

#include <cstdint>
#include <span>
#include <vector>

#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TextInputClient.hpp"

namespace haylen::platform {

// The text input of the engine over `haylen.platform.TextInput`, whose enums keep the order of those of the engine. Without a provider it edits nothing, so the app types through the key and character events of the window.
class ContractTextInput final : public TextInput {
  public:
    explicit ContractTextInput(TextInputClient value) noexcept : client(value) {}

    [[nodiscard]] bool isNative() const noexcept override;
    [[nodiscard]] bool isOpenedAtEnd() const noexcept override;
    void edit(const Field& field) override;
    void finish() override;
    void setVisibleFields(std::span<const Field> fields, float tapSlop) override;
    void submitForm(std::uint64_t form) override;
    void showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) override;
    void hideEditMenu() override;

    // The field in the form of the contract borrows the text of the field of the engine.
    [[nodiscard]] static TextInputClient::Field write(const Field& value) noexcept;
    static void read(const TextInputClient::Field& value, Field& field);

  private:
    TextInputClient client;

    // The fields of the last list and the commands of the last menu in the form of the contract, in storage that every call reuses.
    std::vector<HaylenPlatformTextInputField> visible;
    std::vector<std::uint32_t> commandList;
};

} // namespace haylen::platform
