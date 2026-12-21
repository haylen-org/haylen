#pragma once

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::ui {

class SecretField final : public TextEntry {
  public:
    static void describe(KindBuilder<SecretField>& builder);

  protected:
    [[nodiscard]] platform::TextInput::Keyboard getKeyboard() const noexcept override {
        return platform::TextInput::Keyboard::Password;
    }
    void render(Context& context, const math::Rect2D& bounds) override;
};

} // namespace haylen::ui
