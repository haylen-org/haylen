#pragma once

#include <cstddef>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A column of settings rows and section titles with room between sections.
class SettingsForm final : public Component {
  public:
    static void describe(KindBuilder<SettingsForm>& builder) {
        builder.name("SettingsForm");
    }

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    // Section titles get extra space above them, except the first one.
    [[nodiscard]] static float getSpacingBefore(Context& context, const Component& child, bool first);
};

} // namespace haylen::ui
