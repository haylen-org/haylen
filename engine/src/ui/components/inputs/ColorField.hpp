#pragma once

#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/Popup.hpp"

namespace haylen::ui {

// A swatch with the color in text that opens a color picker.
class ColorField final : public Component {
  public:
    // The color that the person picked, written as `#AARRGGBB`.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string value;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("ColorFieldChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::value>("value");
        }
    };

    static void describe(KindBuilder<ColorField>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    static constexpr float kPickerWidth = 360.0F;

    math::Color value = math::Color::white();
    bool alpha = true;
    Popup popup;

    // ImGui lays the picker out as it draws it, so its popup takes the height the picker had in the last frame, which the hidden first frame of a popup measures.
    float pickerHeight = 0.0F;
};

} // namespace haylen::ui
