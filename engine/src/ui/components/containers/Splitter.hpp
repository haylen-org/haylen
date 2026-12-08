#pragma once

#include <cstddef>
#include <string_view>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

// Two children beside each other, or stacked when vertical, with a handle between them that the player can drag. The handle takes the focus, and the arrows along the split move it.
class Splitter final : public Component {
  public:
    // The share of the splitter that the first child takes once the person moved the handle.
    struct Resized {
        static constexpr std::string_view kName = "resize";

        float ratio = 0.0F;

        static void describe(core::TypeBuilder<Resized>& type) {
            type.name("SplitterResized").category(core::TypeDescriptor::Category::Event).field<&Resized::ratio>("ratio");
        }
    };

    static void describe(KindBuilder<Splitter>& builder);

    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return vertical ? direction == FocusDirection::Up || direction == FocusDirection::Down : direction == FocusDirection::Left || direction == FocusDirection::Right;
    }
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 2;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect& bounds) override;
    void render(Context& context, const math::Rect& bounds) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    static constexpr float kFocusStep = 0.05F;
    static constexpr float kMinRatio = 0.05F;
    static constexpr float kMaxRatio = 0.95F;

    [[nodiscard]] float getFirstLength(Context& context, const math::Rect& bounds) const;
    [[nodiscard]] math::Rect getDivider(Context& context, const math::Rect& bounds, float first) const;

    float ratio = 0.5F;
    bool vertical = false;
    bool dragging = false;
};

} // namespace haylen::ui
