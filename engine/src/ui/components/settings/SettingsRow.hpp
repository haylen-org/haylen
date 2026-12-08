#pragma once

#include <cstddef>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/TextValue.hpp"

namespace haylen::ui {

// A setting with its label and caption on the left and its control on the right.
class SettingsRow final : public Component {
  public:
    static void describe(KindBuilder<SettingsRow>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    TextValue label;
    TextValue caption;
};

} // namespace haylen::ui
