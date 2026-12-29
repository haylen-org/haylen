#pragma once

#include <string>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// A picture that works as a button, with optional pictures for hover and press and optional text on top.
class ImageButton final : public Component {
  public:
    // The press of the button, which the person finished over it, and how many quick clicks in one place it ends, 2 for a double click.
    struct Clicked {
        static constexpr std::string_view kName = "click";

        int clicks = 1;

        static void describe(core::TypeBuilder<Clicked>& type) {
            type.name("ImageButtonClicked").category(core::TypeDescriptor::Category::Event).field<&Clicked::clicks>("clicks");
        }
    };

    static void describe(KindBuilder<ImageButton>& builder);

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
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    std::string image;
    std::string hoverImage;
    std::string pressedImage;
    TextValue text;
    float scale = 1.0F;
    math::Color tint = math::Color::white();
};

} // namespace haylen::ui
