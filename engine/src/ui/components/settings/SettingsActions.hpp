#pragma once

#include <cstddef>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"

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
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    [[nodiscard]] bool isStacked(Context& context, float width);
};

} // namespace haylen::ui
