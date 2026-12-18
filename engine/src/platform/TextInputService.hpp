#pragma once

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

  private:
    std::function<TextInput&()> find;

    // The field being edited and the fields on the screen, in storage that every call reuses.
    TextInput::Field edited;
    std::vector<TextInput::Field> visible;
};

} // namespace haylen::platform
