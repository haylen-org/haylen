#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// A strip of tabs over the child of the selected tab. Children follow the order of the items.
class Tabs final : public Component {
  public:
    // The tab that the person picked.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("TabsSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item");
        }
    };

    static void describe(KindBuilder<Tabs>& builder);

    [[nodiscard]] bool describeAccessibility(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return kUnlimitedChildren;
    }

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    [[nodiscard]] float getTabWidth(Context& context, const ChoiceItem& item) const;
    [[nodiscard]] int getSelectedIndex() const;
    [[nodiscard]] math::Rect2D getTab(Context& context, const math::Rect2D& bounds, std::size_t index) const;
    [[nodiscard]] Component* getSelectedChild() const;

    std::vector<ChoiceItem> items;
    std::string selected;
    int hoveredTab = -1;
};

} // namespace haylen::ui
