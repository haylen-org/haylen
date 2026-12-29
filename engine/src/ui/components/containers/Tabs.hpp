#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "haylen/ui/input/GestureInterest.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/SidewaysScroll.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// A strip of tabs over the child of the selected tab. Children follow the order of the items. A strip wider than the node scrolls sideways under a finger, the wheel and a trackpad, fades along the edges past which its tabs continue, and brings the tab that is selected or takes the focus into view.
class Tabs final : public Component {
  public:
    // The tab that the person picked.
    struct Changed {
        static constexpr std::string_view kName = "change";

        std::string selected;

        static void describe(core::TypeBuilder<Changed>& type) {
            type.name("TabsChanged").category(core::TypeDescriptor::Category::Event).field<&Changed::selected>("selected");
        }
    };

    static void describe(KindBuilder<Tabs>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

    // A finger that lands on the strip drags it, while the content below keeps its own gestures.
    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

    void saveKeptState(NodeStateStore::State& state) const override {
        state.scrollOffset = scroll.getOffset();
    }

    void restoreKeptState(const NodeStateStore::State& state) override {
        restoredOffset = state.scrollOffset;
    }

  private:
    // The edges of a node land on whole pixels, so a strip that is longer than its node by less than this still fits it.
    static constexpr float kFitSlack = 1.0F;

    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    [[nodiscard]] float getTabWidth(Context& context, const ChoiceItem& item) const;
    [[nodiscard]] int getSelectedIndex() const;
    [[nodiscard]] static math::Rect2D getStrip(Context& context, const math::Rect2D& bounds);

    // Returns where the tab that starts at `x` lies, from the side the UI starts and moved back by the scroll.
    [[nodiscard]] math::Rect2D getTab(Context& context, const math::Rect2D& strip, float x, float width) const;
    void followStrip(Context& context, const math::Rect2D& strip);
    void revealSelected(Context& context, const math::Rect2D& strip);

    // Clips and fades what a painter draws of a strip that scrolls until `endStrip`, and leaves one that fits as it is.
    void beginStrip(Painter& painter, Context& context, const math::Rect2D& strip) const;
    void endStrip(Painter& painter, Context& context, const math::Rect2D& strip) const;
    [[nodiscard]] Component* getSelectedChild() const;

    std::vector<ChoiceItem> items;
    std::string selected;
    int hoveredTab = -1;
    SidewaysScroll scroll;

    // Whether the strip still glides to the tab that took the focus.
    bool revealingFocus = false;

    // The scroll on the pixels of the screen, which the tabs draw at, and where the strip drew last, which tells the gestures of a press before the frame draws.
    float offset = 0.0F;
    math::Rect2D drawnStrip;

    // The tab that the strip last brought into view, and the width of the strip then.
    std::string revealed;
    float revealedWidth = -1.0F;

    // The scroll of the node that this one replaced, which it takes once it knows how far it scrolls.
    std::optional<double> restoredOffset;
};

} // namespace haylen::ui
