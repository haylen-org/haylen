#pragma once

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/TextEditor.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::ui {

class TextArea final : public TextEntry {
  public:
    static void describe(KindBuilder<TextArea>& builder);

  protected:
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    int rows = 4;
    TextEditor::Scrolling scrolling;
};

} // namespace haylen::ui
