#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/TextValue.hpp"

namespace haylen::ui {

class FormField final : public Component {
  public:
    static void describe(KindBuilder<FormField>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;

  private:
    [[nodiscard]] std::string_view getNoteText(Context& context) const;

    TextValue label;
    TextValue help;
    TextValue error;
    bool required = false;
};

} // namespace haylen::ui
