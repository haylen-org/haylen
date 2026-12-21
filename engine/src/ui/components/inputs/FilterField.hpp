#pragma once

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::ui {

// A search field with a magnifier and a button that clears it.
class FilterField final : public TextEntry {
  public:
    static void describe(KindBuilder<FilterField>& builder);

  protected:
    [[nodiscard]] platform::TextInput::Keyboard getKeyboard() const noexcept override {
        return platform::TextInput::Keyboard::Search;
    }
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // The magnifier and the clear button take a square of this share of the height of the field.
    [[nodiscard]] static float getIconSize(const math::Rect2D& bounds) noexcept {
        return bounds.height * 0.6F;
    }

    InteractionState clearState;
};

} // namespace haylen::ui
