#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/PopupField.hpp"

namespace haylen::ui {

// A field showing the selected item that opens a list of the others.
class Combo final : public Component {
  public:
    // The item that the person picked in the list.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string selected;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("ComboChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::selected>("selected");
        }
    };

    static void describe(KindBuilder<Combo>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    [[nodiscard]] float measureLeastWidth(Context& context) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;

    std::vector<ChoiceItem> items;
    std::string selected;
    TextValue placeholder;
    Popup popup{"##list"};
    PopupField field;
};

} // namespace haylen::ui
