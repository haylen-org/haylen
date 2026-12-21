#pragma once

#include <cstddef>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A row of buttons at the end of a form, such as cancel and save, which stack across the width of the form when they do not fit in one row.
class SettingsActions final : public Component {
  public:
    static void describe(KindBuilder<SettingsActions>& builder) {
        builder.name("SettingsActions");
    }

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    [[nodiscard]] bool isStacked(LayoutContext& layout, float width);
};

} // namespace haylen::ui
