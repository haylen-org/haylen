#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/layout/Constraints.hpp"
#include "ui/SidewaysScroll.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/GridColumns.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

// A collection of rows under a header of columns, which the data grid and the tree table build on. The header is a band above the rows, not an item, so the indices of the collection count the rows alone, and its titles line up with the cells of the rows beside the lane of the scroll bar. The person drags a title to move its column among the others of its group, pinned or not, drags the end of a title to resize its column and types into the field of a filterable column under its title, and each change shows at once and reports an event. The columns that are not pinned scroll sideways under the wheel, the trackpad and a finger while they are wider than the body of the rows, and the pinned ones stay.
class GridCollection : public Collection {
  public:
    // The text that the person typed into the filter of a column, which the app filters its list by.
    struct Filtered {
        static constexpr std::string_view kName = "filter";

        std::string column;
        std::string text;

        static void describe(core::TypeBuilder<Filtered>& type) {
            type.name("GridCollectionFiltered").category(core::TypeDescriptor::Category::Event).field<&Filtered::column>("column").field<&Filtered::text>("text");
        }
    };

    // The column that the person resized and its new width.
    struct ColumnResized {
        static constexpr std::string_view kName = "resizeColumn";

        std::string column;
        float width = 0.0F;

        static void describe(core::TypeBuilder<ColumnResized>& type) {
            type.name("GridCollectionColumnResized").category(core::TypeDescriptor::Category::Event).field<&ColumnResized::column>("column").field<&ColumnResized::width>("width");
        }
    };

    // The column that the person moved and its new place among the columns, from one.
    struct ColumnMoved {
        static constexpr std::string_view kName = "moveColumn";

        std::string column;
        std::size_t index = 0;

        static void describe(core::TypeBuilder<ColumnMoved>& type) {
            type.name("GridCollectionColumnMoved").category(core::TypeDescriptor::Category::Event).field<&ColumnMoved::column>("column").field<&ColumnMoved::index>("index");
        }
    };

    // Describes the properties `columns` and `filters` and the events of the header, for a kind that builds on a grid.
    template <typename Kind> static void describeColumns(KindBuilder<Kind>& builder) {
        builder.template event<Filtered>();
        builder.template event<ColumnResized>();
        builder.template event<ColumnMoved>();
        builder.template custom<&GridCollection::readColumns, &GridCollection::writeColumns>("columns", {.invalidation = Invalidation::kStructure | Invalidation::kAccessibility, .player = true});
        builder.template custom<&GridCollection::readFilters, &GridCollection::writeFilters>("filters", {.invalidation = Invalidation::kAccessibility, .player = true});
    }

    [[nodiscard]] GestureInterest getGestureInterest(const PointerEvent& down) const override;

    // The field of a filter hears the keys and the text while it edits.
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

  protected:
    // The column the rows are sorted by and whether they go from the highest value down.
    struct Sort {
        std::size_t column = 0;
        bool descending = false;
    };

    // A grid whose rows the person sorts and edits takes the keys of a data grid in its columns, and a grid of indented rows leaves the room of the depth of each item before its first column.
    GridCollection(bool sortsAndEdits, bool indenting);

    [[nodiscard]] const GridColumns& getColumns() const noexcept {
        return columns;
    }

    // How far the columns that are not pinned scroll sideways, and the span of the cells across the rows when they last drew, in UI coordinates.
    [[nodiscard]] float getSidewaysOffset() const noexcept {
        return static_cast<float>(sideways.getOffset());
    }
    [[nodiscard]] const math::Rect2D& getRowSpan() const noexcept {
        return rowSpan;
    }

    // Whether left or right moves toward the last column.
    [[nodiscard]] bool isForward(FocusDirection direction) const noexcept {
        return sideways.isForward(direction);
    }

    // Whether the columns that are not pinned go on toward a direction.
    [[nodiscard]] bool scrollsToward(FocusDirection direction) const noexcept {
        return sideways.canMove(direction);
    }

    // Scrolls the columns that are not pinned sideways so a column shows whole in the body of the rows.
    void revealColumn(Context& context, std::size_t column);

    // Scrolls the columns that are not pinned sideways by a step of the theme toward a direction.
    void scrollSideways(Context& context, FocusDirection direction);

    // The sort that the header shows, or none.
    [[nodiscard]] virtual std::optional<Sort> getSort() const {
        return std::nullopt;
    }

    // Answers a press of the title of a sortable column.
    virtual void sortBy(Context&, std::size_t) {}

    void completeProperties(const PropertyReader& reader) override;
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layoutPass, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layoutPass, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;
    void paint(PaintContext& paintContext, Painter& painter) override;
    void paintHighlight(PaintContext& paintContext, Painter& painter) override;
    void prepareCell(Context& context, CollectionCell& cell) override;

  private:
    // The filter of a column: its key, the text that the person typed and what its field shows.
    struct Filter {
        std::string key;
        std::string text;
        EditableText field;
    };

    // A title that the person drags: the column, whether its end resizes it or the title moves it, where the press began and where the pointer is now.
    struct TitleDrag {
        std::size_t column = 0;
        bool resizing = false;
        bool moving = false;
        bool dropped = false;
        float start = 0.0F;
        float current = 0.0F;
    };

    // The width of the handle at the end of a resizable title.
    static constexpr float kHandleWidth = 12.0F;

    void readColumns(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeColumns(std::string_view name) const;
    void readFilters(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeFilters(std::string_view name) const;

    // Returns where the header lies in the content of the grid, across the span of the cells, and where its titles lie in it.
    [[nodiscard]] math::Rect2D getHeader(Context& context, const math::Rect2D& content) const;
    [[nodiscard]] static math::Rect2D getTitles(Context& context, const math::Rect2D& header);

    // Lets the person press, move and resize the titles, and names every title to screen readers.
    void drawTitles(Context& context, const math::Rect2D& titles);
    [[nodiscard]] bool followTitle(Context& context, std::size_t column, bool resizing, const Widgets::Interaction& state);
    void dropTitle(Context& context, const math::Rect2D& titles);
    [[nodiscard]] std::size_t findDropPlace(Context& context, const math::Rect2D& titles, float pointer) const;
    [[nodiscard]] float findDropEdge(Context& context, const math::Rect2D& titles, std::size_t place) const;

    // Runs the field of each filterable column under its title.
    void drawFilters(Context& context, const math::Rect2D& band);

    // Follows the wheel, the trackpad and a finger across the rows, and moves the columns that are not pinned.
    void followSideways(Context& context, const math::Rect2D& rows);

    // Paints the mark of a title being moved or the line of a column being resized over the header.
    void paintTitleDrag(Context& context, const math::Rect2D& titles);

    // The filters follow the columns by their keys, so the text of a column stays when the columns change.
    void matchFilters();

    const bool indents;
    GridColumns columns;
    std::vector<Filter> filters;

    // The filters by the key of their column, which the app set and the columns read once they change.
    core::Json filterTexts = core::Json::object();

    // The state of each title of the header in the last frame, which its highlight paints.
    std::vector<InteractionState> titleStates;
    std::vector<InteractionState> pendingStates;
    std::optional<TitleDrag> titleDrag;

    SidewaysScroll sideways;
    math::Rect2D rowSpan;

    // Where the titles drew last, which tells the gestures of a press before the frame draws.
    math::Rect2D drawnTitles;

    // Where the paint put the header, from the corner of the content, and the scroll it painted the titles at, which a scroll bar that comes or goes and a scroll sideways change.
    math::Rect2D paintedHeader;
    float paintedOffset = 0.0F;
};

} // namespace haylen::ui
