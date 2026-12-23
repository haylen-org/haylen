#pragma once

#include <cstddef>
#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class FormField final : public Component {
  public:
    static void describe(KindBuilder<FormField>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;

  private:
    [[nodiscard]] std::string_view getLabelText(Context& context) const;
    [[nodiscard]] std::string_view getNoteText(Context& context) const;

    TextValue label;
    TextValue help;
    TextValue error;
    bool required = false;

    // Where the help or the error starts below the top of the field and how tall it is, from the last arrange.
    float noteTop = 0.0F;
    float noteHeight = 0.0F;
};

} // namespace haylen::ui
