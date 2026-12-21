#pragma once

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Spacer final : public Component {
  public:
    static void describe(KindBuilder<Spacer>& builder) {
        builder.name("Spacer");
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext&, const Constraints&) override;
    void render(Context&, const math::Rect2D&) override {}
};

} // namespace haylen::ui
