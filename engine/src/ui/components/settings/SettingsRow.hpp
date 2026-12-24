#pragma once

#include <cstddef>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A setting with its label and caption on the left and its control on the right, or below them where the longest value of the control and the label do not fit side by side.
class SettingsRow final : public Component {
  public:
    static void describe(KindBuilder<SettingsRow>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    // How the row shares its width: the width of the label column, whether the label gave up room for the control and whether the control lies below the label.
    struct Split {
        float labelWidth = 0.0F;
        bool tight = false;
        bool stacked = false;
    };

    [[nodiscard]] Split shareWidth(LayoutContext& layout, float available);
    [[nodiscard]] math::Vec2 measureText(Context& context, float width) const;

    TextValue label;
    TextValue caption;

    // The split of the last arrange and how tall the label and the caption are at the width of the label column there, so the row places them as it draws.
    Split split;
    float labelHeight = 0.0F;
    float captionHeight = 0.0F;
};

} // namespace haylen::ui
