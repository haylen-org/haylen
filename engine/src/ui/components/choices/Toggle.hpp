#pragma once

#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class Toggle final : public Component {
  public:
    // The state that the person switched the toggle to.
    struct Changed {
        static constexpr std::string_view kName = "change";

        bool checked = false;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("ToggleChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::checked>("checked");
        }
    };

    static void describe(KindBuilder<Toggle>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] Alignment getDefaultAlignment() const noexcept override {
        return Alignment::Start;
    }
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;

  private:
    TextValue text;
    bool checked = false;

    // Where the knob stands between off at 0 and on at 1, eased, as the switch last painted it.
    float eased = -1.0F;
};

} // namespace haylen::ui
