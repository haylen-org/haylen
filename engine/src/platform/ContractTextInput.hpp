#pragma once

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
    void edit(const Field& field) override;
    void finish() override;
    void setVisibleFields(std::span<const Field> fields, float tapSlop) override;

    // The field in the form of the contract borrows the text of the field of the engine.
    [[nodiscard]] static TextInputClient::Field write(const Field& value) noexcept;
    static void read(const TextInputClient::Field& value, Field& field);

  private:
    TextInputClient client;

    // The fields of the last list in the form of the contract, in storage that every list reuses.
    std::vector<HaylenPlatformTextInputField> visible;
};

} // namespace haylen::platform
