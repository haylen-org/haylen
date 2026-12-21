#pragma once

#include <array>
#include <string_view>
#include <utility>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::ui {

// A single line of text, typed with the on-screen keyboard its keyboard property names.
class TextField final : public TextEntry {
  public:
    static void describe(KindBuilder<TextField>& builder);

  protected:
    [[nodiscard]] platform::TextInput::Keyboard getKeyboard() const noexcept override {
        return keyboard;
    }
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    // Multiline and password keyboards belong to `textArea` and `secretField`.
    static constexpr std::array<platform::TextInput::Keyboard, 7> kKeyboards{platform::TextInput::Keyboard::Text, platform::TextInput::Keyboard::Number, platform::TextInput::Keyboard::Decimal, platform::TextInput::Keyboard::Phone, platform::TextInput::Keyboard::Email, platform::TextInput::Keyboard::Url, platform::TextInput::Keyboard::Search};

    platform::TextInput::Keyboard keyboard = platform::TextInput::Keyboard::Text;
};

} // namespace haylen::ui
