#pragma once

#include <cstdint>
#include <optional>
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
#include "ui/TextEditor.hpp"

namespace haylen::ui {

// A swatch with the color in text that opens a color picker, with a square of saturation and value, a bar of hue and a bar of opacity, which follow the pointer that presses them, and a field of the color in text.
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
    // The areas of the picker: the square of saturation and value, the bar of hue, for a field with opacity the bar of opacity, and the field of the color in text under them.
    struct Parts {
        math::Rect square;
        math::Rect hue;
        std::optional<math::Rect> opacity;
        math::Rect text;
    };

    // The parts of the picker that a press presses, which hold the pointer from the press until it lifts.
    static constexpr std::uint32_t kSquarePart = 1;
    static constexpr std::uint32_t kHuePart = 2;
    static constexpr std::uint32_t kOpacityPart = 3;

    static constexpr float kPickerWidth = 360.0F;

    // The size of the squares of the checkerboard that shows through the bar of opacity, as a share of the width of the bar.
    static constexpr float kCheckerShare = 0.5F;

    [[nodiscard]] Parts place(Context& context, const math::Rect& box) const;
    [[nodiscard]] float measureSquare(Context& context) const;

    // Moves the color to where a press of a part of the picker holds the pointer, and returns whether the color changed.
    bool pick(const Parts& parts);

    // Edits the color in text, and returns whether the color changed.
    bool type(Context& context, const math::Rect& field);
    static void writeColor(std::string& written, math::Color color, bool opacity);
    void paintPicker(Context& context, const Parts& parts) const;
    static void paintMarker(Painter& painter, const math::Rect& bar, float share);

    // The hue, saturation and value that the picker shows, which keep the hue of a gray and the hue and saturation of black while the person picks.
    void followValue();

    math::Color value = math::Color::white();
    bool alpha = true;
    Popup popup;
    math::Color::Hsv picked{};
    math::Color pickedColor = math::Color::white();
    std::string entry;
    bool entryInvalid = false;
    TextEditor::Look entryLook;
};

} // namespace haylen::ui
