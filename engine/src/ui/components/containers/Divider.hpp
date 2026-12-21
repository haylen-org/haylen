#pragma once

#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Divider final : public Component {
  public:
    static void describe(KindBuilder<Divider>& builder);

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints&) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    bool vertical = false;
    std::optional<Theme::Color> color;
};

} // namespace haylen::ui
