#pragma once

#include <cstddef>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// Keeps its child inside the safe area, for GUIs that cover the whole screen but hold controls the notch must not hide.
class SafeArea final : public Component {
  public:
    static void describe(KindBuilder<SafeArea>& builder) {
        builder.name("SafeArea");
    }

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
};

} // namespace haylen::ui
