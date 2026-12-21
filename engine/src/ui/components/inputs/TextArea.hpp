#pragma once

#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/inputs/TextEntry.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

class TextArea final : public TextEntry {
  public:
    static void describe(KindBuilder<TextArea>& builder);

    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

  protected:
    [[nodiscard]] platform::TextInput::Keyboard getKeyboard() const noexcept override {
        return platform::TextInput::Keyboard::Multiline;
    }
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    int rows = 4;
    bool penScrolls = true;
    EditableText::Scrolling scrolling;
};

} // namespace haylen::ui
