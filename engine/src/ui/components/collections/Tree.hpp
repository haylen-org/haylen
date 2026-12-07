#pragma once

#include <cstddef>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

// Nested items that open and close. The open items start from the `expanded` property and then follow the player. Every row takes the focus, and right opens and left closes the focused item.
class Tree final : public Component {
  public:
    [[nodiscard]] std::string_view getKind() const noexcept override {
        return "tree";
    }
    [[nodiscard]] bool describe(Context& context, platform::AccessibilityElement& element) const override;
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
    }

  protected:
    [[nodiscard]] bool isFocusable() const noexcept override {
        return true;
    }

    void readProperties(PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(Context& context, float availableWidth) override;
    void render(Context& context, const math::Rect& bounds) override;
    void collectPlayerValues(core::Json& values) const override {
        values["selected"] = selected;
        values["expanded"] = expanded;
    }
    void saveKeptState(NodeStateStore::State& state) const override {
        state.expanded = expanded;
    }
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    [[nodiscard]] float measureWidth(Context& context, const std::vector<ChoiceItem>& branch, int depth) const;

    // Returns the first item that shows and can take the focus, the one with the id when an id is given.
    [[nodiscard]] const ChoiceItem* findShown(const std::vector<ChoiceItem>& branch, std::string_view wanted) const;
    [[nodiscard]] std::size_t countVisible(const std::vector<ChoiceItem>& branch) const;
    void drawItems(Context& context, const math::Rect& bounds, const std::vector<ChoiceItem>& branch, int depth, float& y);
    void toggle(Context& context, const ChoiceItem& item);
    void addPart(Context& context, const ChoiceItem& item, const math::Rect& area, bool open) const;

    std::vector<ChoiceItem> items;
    std::string selected;
    std::set<std::string, std::less<>> expanded;

    // Whether the app named the open items, which then win over those of the node that this one replaced.
    bool expandedGiven = false;
    std::optional<FocusDirection> pressedDirection;
    std::string focused;
};

} // namespace haylen::ui
