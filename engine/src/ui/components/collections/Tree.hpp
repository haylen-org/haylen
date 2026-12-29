#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/collections/ShownRows.hpp"

namespace haylen::ui {

// Nested items that open and close. The open items start from the `expanded` property and then follow the player. Every row takes the focus, and right opens and left closes the focused item.
class Tree final : public Component {
  public:
    // The item that the person chose and how many quick clicks in one place chose it, 2 for a double click.
    struct Selected {
        static constexpr std::string_view kName = "select";

        std::string item;
        int clicks = 1;

        static void describe(core::TypeBuilder<Selected>& type) {
            type.name("TreeSelected").category(core::TypeDescriptor::Category::Event).field<&Selected::item>("item").field<&Selected::clicks>("clicks");
        }
    };

    // The item that the person opened or closed, with whether it is open now.
    struct Toggled {
        static constexpr std::string_view kName = "toggle";

        std::string item;
        bool expanded = false;

        static void describe(core::TypeBuilder<Toggled>& type) {
            type.name("TreeToggled").category(core::TypeDescriptor::Category::Event).field<&Toggled::item>("item").field<&Toggled::expanded>("expanded");
        }
    };

    static void describe(KindBuilder<Tree>& builder);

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
    void saveKeptState(NodeStateStore::State& state) const override {
        state.expanded = expanded;
    }
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    void readExpanded(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeExpanded(std::string_view name) const;
    [[nodiscard]] float measureWidth(Context& context, const std::vector<ChoiceItem>& branch, int depth) const;

    // Returns the first item that shows and can take the focus, the one with the id when an id is given.
    [[nodiscard]] const ChoiceItem* findShown(const std::vector<ChoiceItem>& branch, std::string_view wanted) const;
    [[nodiscard]] float measureHeight(Context& context, const std::vector<ChoiceItem>& branch) const;
    void drawItems(Context& context, const math::Rect2D& bounds, const std::vector<ChoiceItem>& branch, int depth, float& y, std::size_t& row);
    void paintItems(PaintContext& paintContext, Painter& painter, const std::vector<ChoiceItem>& branch, int depth, float& y, std::size_t& row, bool highlight);
    void toggle(Context& context, const ChoiceItem& item);
    void addPart(Context& context, ItemStack::Id row, const ChoiceItem& item, const math::Rect2D& area, bool open) const;

    std::vector<ChoiceItem> items;
    std::string selected;
    std::set<std::string, std::less<>> expanded;

    // Whether the app named the open items, which then win over those of the node that this one replaced.
    bool expandedGiven = false;
    std::optional<FocusDirection> pressedDirection;
    std::string focused;
    ShownRows shown;
};

} // namespace haylen::ui
