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
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/NodeStateStore.hpp"
#include "ui/components/collections/CollectionTree.hpp"
#include "ui/components/collections/GridCollection.hpp"

namespace haylen::ui {

// Nested items in rows of values under a header of columns, on the core of a collection. The open items start from the `expanded` property and then follow the person, the arrow before the first column of a row opens and closes its item, and right opens and left closes the focused item. An item that has children the app did not give yet shows a row that loads under it once it opens and asks the app for them once, and the app gives them through `items`. The rows that show are the items of the collection, so its indices count the rows from the top.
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

    // The open item whose children the app did not give yet, which the app loads and gives through `items`.
    struct LoadRequested {
        static constexpr std::string_view kName = "loadChildren";

        std::string item;

        static void describe(core::TypeBuilder<LoadRequested>& type) {
            type.name("TreeTableLoadRequested").category(core::TypeDescriptor::Category::Event).field<&LoadRequested::item>("item");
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
    void render(Context& context, const math::Rect2D& bounds) override;
    [[nodiscard]] bool takePress(Context& context, std::size_t index, const math::Rect2D& rect, std::optional<math::Vec2> point) override;
    void paintCell(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect2D& rect) override;
    void saveKeptState(NodeStateStore::State& state) const override {
        state.expanded = tree.getExpanded();
    }
    void restoreKeptState(const NodeStateStore::State& state) override;

  private:
    // The id of the row that loads the children of an item starts with this, which no id of the app does, since the ids that start with `#` belong to the engine.
    static constexpr std::string_view kLoadingPrefix = "#loading/";

    static constexpr std::size_t kMaxDepth = 64;

    void readItems(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeItems(std::string_view name) const;
    void readExpanded(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeExpanded(std::string_view name) const;

    [[nodiscard]] static CollectionTree::Item readItem(const PropertyReader& reader, std::string_view name, const core::Json& value, std::size_t depth, std::set<std::string, std::less<>>& ids);
    [[nodiscard]] static core::Json writeBranch(const std::vector<CollectionTree::Item>& branch);

    // Lists the rows of the tree again once the items, the open items or the room of a level changed, gives them to the collection and returns whether they changed.
    bool refreshRows();

    [[nodiscard]] math::Rect2D getArrow(Context& context, const math::Rect2D& rect, std::uint16_t depth) const;
    void toggle(Context& context, const std::string& item);

    CollectionTree tree;

    // Whether the app named the open items, which then win over those of the node that this one replaced.
    bool expandedGiven = false;

    std::shared_ptr<CollectionItems> shownItems;

    // Whether the room of a level changed since the rows were listed, which lists them again with the tree as it is.
    bool indentChanged = true;

    // The room of one level of the tree, the size of an icon of the theme of the node.
    float indent = 0.0F;
    std::optional<std::string> pendingToggle;
};

} // namespace haylen::ui
