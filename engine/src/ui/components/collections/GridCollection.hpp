#pragma once

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/components/collections/GridColumns.hpp"

namespace haylen::ui {

// A collection of rows under a header of columns, which the data grid and the tree table build on. The header is a band above the rows, not an item, so the indices of the collection count the rows alone, and its titles line up with the cells of the rows beside the lane of the scroll bar.
class GridCollection : public Collection {
  public:
    // Describes the property `columns`, for a kind that builds on a grid.
    template <typename Kind> static void describeColumns(KindBuilder<Kind>& builder) {
        builder.template custom<&GridCollection::readColumns, &GridCollection::writeColumns>("columns", {.invalidation = Invalidation::kStructure | Invalidation::kAccessibility});
    }

  protected:
    // The column the rows are sorted by and whether they go from the highest value down.
    struct Sort {
        std::size_t column = 0;
        bool descending = false;
    };

    // A grid whose columns sort takes the key `sortable` in each column, and a grid of indented rows leaves the room of the depth of each item before its first column.
    GridCollection(bool sorting, bool indenting);

    [[nodiscard]] const GridColumns& getColumns() const noexcept {
        return columns;
    }

    // The sort that the header shows, or none.
    [[nodiscard]] virtual std::optional<Sort> getSort() const {
        return std::nullopt;
    }

    // Answers a press of the title of a sortable column.
    virtual void sortBy(Context&, std::size_t) {}

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layoutPass, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layoutPass, const math::Rect& bounds) override;
    void render(Context& context, const math::Rect& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;

  private:
    void readColumns(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeColumns(std::string_view name) const;

    // Returns where the titles lie in the content of the grid, across the span of the cells.
    [[nodiscard]] math::Rect getHeader(Context& context, const math::Rect& content) const;

    // Lets the person press the titles of the sortable columns, and names every title to screen readers.
    void drawHeader(Context& context, const math::Rect& header);

    const bool sorts;
    const bool indents;
    GridColumns columns;

    // The state of each title of the header in the last frame, which its highlight paints.
    std::vector<InteractionState> headerStates;
    std::vector<InteractionState> pendingStates;

    // Where the paint put the titles, from the corner of the content, which a scroll bar that comes or goes moves.
    math::Rect paintedHeader;
};

} // namespace haylen::ui
