#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

class RadioGroup final : public Component {
  public:
    // The id of the option that the person picked.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string selected;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("RadioGroupChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::selected>("selected");
        }
    };

    static void describe(KindBuilder<RadioGroup>& builder);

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
    // Two sums of the same widths differ by the error of floats, far below a pixel.
    static constexpr float kLineSlack = 0.01F;

    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;

    // Places the options from the origin in a group of a width, left to right, and returns the size they take.
    math::Vec2 placeOptions(Context& context, float width);
    [[nodiscard]] math::Rect2D getPlace(const Context& context, const math::Rect2D& bounds, std::size_t index) const noexcept;
    void paintOptions(PaintContext& paintContext, Painter& painter, bool marks);
    [[nodiscard]] std::string getFocusTarget() const;

    std::vector<ChoiceItem> items;
    std::vector<math::Rect2D> places;

    // The state of the pointer over each option as it last drew.
    std::vector<InteractionState> optionStates;
    std::string selected;
    bool horizontal = false;
};

} // namespace haylen::ui
