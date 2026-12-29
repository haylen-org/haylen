#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Insets.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/text/Style.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// A row of joined segments of which one is selected, such as a filter between views. A click or tap picks a segment, left and right move the selection while it has the focus, and accept moves it to the next segment.
class SegmentedControl final : public Component {
  public:
    // The id of the segment that the person picked.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string selected;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("SegmentedControlChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::selected>("selected");
        }
    };

    static void describe(KindBuilder<SegmentedControl>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    // Labels too wide for their segments draw smaller, down to this share of the size of their font, and wrap onto more lines below it.
    static constexpr float kMinLabelScale = 0.75F;

    // The room a segment keeps beside the longest word of its label, since its edges fall on whole pixels.
    static constexpr float kWordRoom = 1.0F;

    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    [[nodiscard]] math::Insets getPadding(Context& context) const;
    [[nodiscard]] float layOut(Context& context, float width);
    [[nodiscard]] static float getLongestWord(Context& context, std::string_view label);
    [[nodiscard]] text::Style getLabelStyle(Context& context, float width) const;
    [[nodiscard]] static math::Rect2D getSegment(const Context& context, const math::Rect2D& inner, float offset, float width);
    void paintLabel(Painter& painter, Context& context, const math::Rect2D& area, std::string_view label, math::Color color) const;
    // Returns the index of the next item that can be picked in a direction, or the current one when there is none.
    [[nodiscard]] int findNext(int from, int direction, bool wrap) const;
    void select(Context& context, int index);

    std::vector<ChoiceItem> items;
    std::string selected;

    // The width of every segment and of the longest word of its label in the last layout, kept so a frame reuses the storage, the share of the size of their font the labels draw at and whether they wrap.
    std::vector<float> widths;
    std::vector<float> words;
    float labelScale = 1.0F;
    bool labelsWrap = false;

    // The room each label keeps from the edges of its segment in the last layout, and the state of the pointer over each segment as it last drew.
    float labelPadding = 0.0F;
    std::vector<InteractionState> segmentStates;
};

} // namespace haylen::ui
