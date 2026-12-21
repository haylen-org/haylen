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

// A small pill that toggles when pressed and, when removable, has its own button to remove it.
class Chip final : public Component {
  public:
    // The selection that the person toggled by pressing the chip.
    struct Changed {
        static constexpr std::string_view kName = "change";

        bool selected = false;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("ChipChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::selected>("selected");
        }
    };

    // The press of the remove button of a removable chip.
    struct Removed {
        static constexpr std::string_view kName = "remove";

        static void describe(core::TypeBuilder<Removed>& type) {
            type.name("ChipRemoved").category(core::TypeDescriptor::Category::Event);
        }
    };

    static void describe(KindBuilder<Chip>& builder);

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

  private:
    // The cross of a removable chip lies at the end of its content, as wide as most of its height.
    [[nodiscard]] math::Rect2D getCross(const Context& context, const math::Rect2D& content) const;

    TextValue text;
    InteractionState chipState;
    InteractionState removeState;
    bool selected = false;
    bool removable = false;
};

} // namespace haylen::ui
