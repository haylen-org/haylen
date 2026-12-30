#pragma once

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/platform/TextInput.hpp"
#include "haylen/platform/TextInputProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.TextInput` for a platform of the engine from the text input of the system that the function finds, which every call reaches while the app plays.
class TextInputService final : public TextInputProvider {
  public:
    explicit TextInputService(std::function<TextInput&()> value);

    [[nodiscard]] bool isNative() noexcept override;
    void edit(const TextInputClient::Field& field) override;
    void finish() noexcept override;
    void setVisibleFields(std::span<const HaylenPlatformTextInputField> fields, float tapSlop) override;
    void submitForm(std::uint64_t form) noexcept override;
    void showEditMenu(std::uint64_t field, math::Rect2D target, std::span<const std::uint32_t> commands) override;
    void hideEditMenu() noexcept override;
    [[nodiscard]] bool isOpenedAtEnd() noexcept override;

  private:
    std::function<TextInput&()> find;

    // The field being edited, the fields on the screen and the commands of the menu, in storage that every call reuses.
    TextInput::Field edited;
    std::vector<TextInput::Field> visible;
    std::vector<TextInput::EditCommand> commandList;
};

} // namespace haylen::platform
