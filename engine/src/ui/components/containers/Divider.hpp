#pragma once

#include <optional>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

class Divider final : public Component {
  public:
    static void describe(KindBuilder<Divider>& builder);

  protected:
    [[nodiscard]] math::Vec2 measureContent(Context& context, float) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    bool vertical = false;
    std::optional<Theme::Color> color;
};

} // namespace haylen::ui
