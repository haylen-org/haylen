#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "ui/components/collections/GridCollection.hpp"

namespace haylen::ui {

// Nested items in rows of values under a header of columns, on the core of a collection. The open items start from the `expanded` property and then follow the person, the arrow before the first column of a row opens and closes its item, and right opens and left closes the focused item. The rows that show are the items of the collection, so its indices count the rows from the top.
class TreeTable final : public GridCollection {
  public:
    // The item that the person opened or closed, with whether it is open now.
    struct Toggled {
        static constexpr std::string_view kName = "toggle";

        std::string item;
        bool expanded = false;

        static void describe(core::TypeBuilder<Toggled>& type) {
            type.name("TreeTableToggled").category(core::TypeDescriptor::Category::Event).field<&Toggled::item>("item").field<&Toggled::expanded>("expanded");
        }
    };

    TreeTable();

    static void describe(KindBuilder<TreeTable>& builder);

    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        return direction == FocusDirection::Left || direction == FocusDirection::Right;
    }

    [[nodiscard]] std::uint8_t describeCellAccessibility(const CollectionCell& cell) const override;

  protected:
    [[nodiscard]] bool makesItems() const noexcept override {
        return true;
    }

    void prepare(Context& context) override;
    void render(Context& context, const math::Rect& bounds) override;
    [[nodiscard]] bool takePress(Context& context, std::size_t index, const math::Rect& rect, std::optional<math::Vec2> point) override;
    void paintCell(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect& rect) override;
    void saveKeptState(NodeStateStore::State& state) const override {
        state.expanded = expanded;
    }
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    // An item of the app: its id, the values that its columns show and the items inside it.
    struct Item {
        std::string id;
        core::Json values;
        std::vector<Item> children;
    };

    // A row that shows, with the depth of its item and whether the item holds others and is open.
    struct Row {
        std::uint16_t depth = 0;
        bool parent = false;
        bool open = false;
    };

    static constexpr std::size_t kMaxDepth = 64;

    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    void readExpanded(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeExpanded(std::string_view name) const;

    [[nodiscard]] static Item readItem(const PropertyReader& reader, std::string_view name, const core::Json& value, std::size_t depth, std::set<std::string, std::less<>>& ids);
    [[nodiscard]] static core::Json writeBranch(const std::vector<Item>& branch);

    // Lists the rows of the items that show again once the items, the open items or the room of a level changed, gives them to the collection and returns whether they changed.
    bool refreshRows();
    void addRows(const std::vector<Item>& branch, std::uint16_t depth, std::vector<CollectionItems::Item>& listed);

    [[nodiscard]] math::Rect getArrow(Context& context, const math::Rect& rect, std::uint16_t depth) const;
    void toggle(Context& context, const std::string& item);

    std::vector<Item> items;
    std::set<std::string, std::less<>> expanded;

    // Whether the app named the open items, which then win over those of the node that this one replaced.
    bool expandedGiven = false;

    std::shared_ptr<CollectionItems> shownItems;
    std::vector<Row> rows;
    bool rowsDirty = true;

    // The room of one level of the tree, the size of an icon of the theme of the node.
    float indent = 0.0F;
    std::optional<std::string> pendingToggle;
};

} // namespace haylen::ui
