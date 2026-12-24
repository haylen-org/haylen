#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/editing/TextValue.hpp"

namespace haylen::ui {

class Context;
class InteractionState;
class Painter;
class PropertyReader;
class SidewaysScroll;

// The columns of a data grid or a tree table: the value of an item that each one shows, its title and its width, the type of the rows that they generate for the collection and the header that names them above the rows. Pinned columns come first and stay in place, and the others lie in the body of the rows, which scrolls sideways while they are wider than it. Columns with a width keep it, and the others share the rest of the body from their minimum widths, in the header and in the rows alike.
class GridColumns final {
  public:
    // What a column shows in its cells: text, a number, a check mark of a boolean or one of the options of the column.
    enum class Type : std::uint8_t {
        Text,
        Number,
        Check,
        Choice,
    };

    // The names of the `pin` of a column, which keeps it in place at the start of the rows or lets it lie in the body that scrolls.
    enum class Pin : std::uint8_t {
        None,
        Start,
    };

    struct Column {
        std::string key;
        TextValue text;
        std::optional<float> width{};
        float minWidth = 0.0F;
        Alignment align = Alignment::Start;
        bool sortable = false;
        bool resizable = true;
        bool movable = true;
        bool pinned = false;
        bool filterable = false;
        Type type = Type::Text;
        bool editable = false;
        std::vector<std::string> options{};

        // The width that the title and the arrow of a sorted column take, which a column without a width of the app is never narrower than.
        float titleWidth = 0.0F;
    };

    // The field of an item of a tree table that holds the room before its first column, which no item of the app names, since the names that start with `#` belong to the engine.
    static constexpr std::string_view kIndentField = "#indent";

    // The parts of a row that hold its columns that scroll: the body, which clips them, and the part inside it that moves by the scroll.
    static constexpr std::string_view kBodyPart = "#body";
    static constexpr std::string_view kScrolledPart = "#scrolled";

    // The narrowest a person resizes a column to, below a minimum width of its own.
    static constexpr float kMinResize = 24.0F;
    static constexpr float kMaxWidth = 10000.0F;

    // A grid whose rows the person sorts and edits, such as a data grid, takes the keys `sortable`, `type`, `editable` and `options` in its columns besides those of every grid.
    explicit GridColumns(bool sortsAndEdits) noexcept : editing(sortsAndEdits) {}

    void read(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json write() const;

    // Measures the titles and takes the growth of the text scale, which the widths in units grow by, and returns whether the columns changed their widths.
    [[nodiscard]] bool followText(Context& context);

    // Returns the types of the collection: the one type `row`, an interactive row whose cells show the values of the columns, with the room of `kIndentField` before the first column when the rows are indented.
    [[nodiscard]] core::Json buildTypes(bool indented) const;

    [[nodiscard]] std::size_t size() const noexcept {
        return columns.size();
    }
    [[nodiscard]] const Column& get(std::size_t column) const noexcept {
        return columns[column];
    }
    [[nodiscard]] std::optional<std::size_t> find(std::string_view key) const noexcept;
    [[nodiscard]] bool hasFilters() const noexcept;

    // Gives a column the width that the person dragged it to on the screen, within its least width and the most a column takes, which it keeps in the units of the app, so the width is the same at every text scale.
    void resize(std::size_t column, float width);
    [[nodiscard]] float getLeastWidth(std::size_t column) const noexcept;

    // Moves a column to a place in the order the columns show, among the columns of its own group, pinned or not.
    void move(std::size_t column, std::size_t place);

    // The columns in the order they show, the pinned ones first.
    [[nodiscard]] const std::vector<std::size_t>& getOrder() const noexcept {
        return order;
    }
    [[nodiscard]] std::size_t getPlace(std::size_t column) const noexcept;

    [[nodiscard]] std::size_t getPinnedCount() const noexcept {
        return pinnedCount;
    }
    [[nodiscard]] float getPinnedWidth() const noexcept {
        return pinnedWidth;
    }

    // Returns how far the body of rows as wide as the area scrolls sideways, which is 0 while its columns fit it.
    [[nodiscard]] float getScrollRange(float width) const noexcept;

    // Returns the equal share of a room that each column that shares it takes, where a column whose minimum is above the share keeps the minimum and leaves less for the others.
    [[nodiscard]] static float shareRoom(float room, std::span<const float> minimums) noexcept;

    [[nodiscard]] static float getTitleHeight(Context& context);
    [[nodiscard]] static float getFilterHeight(Context& context);
    [[nodiscard]] float getHeaderHeight(Context& context) const;

    // Returns where a column lies across an area as wide as the rows, from the side the UI starts, with the columns of the body moved back by the scroll.
    [[nodiscard]] math::Rect2D getColumn(Context& context, std::size_t column, const math::Rect2D& area, float scroll) const;

    // Returns the part of an area as wide as the rows where the columns of the body show, beside the pinned columns.
    [[nodiscard]] math::Rect2D getBody(Context& context, const math::Rect2D& area) const;

    // Returns the column that a point of an area as wide as the rows lies in, or nothing past the columns.
    [[nodiscard]] std::optional<std::size_t> findAt(Context& context, const math::Rect2D& area, float scroll, math::Vec2 point) const;

    // Paints the titles of the columns over a line along the bottom of their band, with the arrow of the column the rows are sorted by. The titles of the body are clipped to it and fade where they continue past it.
    void paintTitles(Painter& painter, Context& context, const math::Rect2D& titles, const SidewaysScroll& scroll, std::optional<std::size_t> sorted, bool descending) const;

    // Paints the surface of the state of each title under it.
    void paintTitleHighlight(Painter& painter, Context& context, const math::Rect2D& titles, float scroll, const std::vector<InteractionState>& states) const;

  private:
    // Orders the columns that show, the pinned ones first, and sums the widths that the layout of the body starts from.
    void arrange();
    [[nodiscard]] float getSharedExtra(float width) const noexcept;
    [[nodiscard]] float getWidth(const Column& column, float extra) const noexcept;
    [[nodiscard]] std::optional<float> getFixedWidth(const Column& column) const noexcept;
    [[nodiscard]] float getMinimumWidth(const Column& column) const noexcept;

    // The width of the arrow of the sorted column and the gap between it and the title.
    [[nodiscard]] static float getArrowWidth(Context& context);
    [[nodiscard]] static float getArrowGap(Context& context);
    [[nodiscard]] core::Json buildCell(const Column& column, bool indented) const;
    [[nodiscard]] static Column readColumn(const PropertyReader& reader, std::string_view name, const core::Json& entry, bool editing);

    // The half of the arrow of the sorted column along its line, as a share of the size of an icon.
    static constexpr float kArrowShare = 0.3F;

    bool editing;
    float growth = 1.0F;
    std::vector<Column> columns;
    std::vector<std::size_t> order;
    std::size_t pinnedCount = 0;
    float pinnedWidth = 0.0F;

    // The least width of the columns of the body, their fixed widths and the minimum widths of the columns that share, and those minimum widths.
    float bodyMinimum = 0.0F;
    std::vector<float> sharedMinimums;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::GridColumns::Type> : EnumTable<haylen::ui::GridColumns::Type> {
    static constexpr std::array<Entry, 4> kNames{{{"text", Value::Text}, {"number", Value::Number}, {"check", Value::Check}, {"choice", Value::Choice}}};
};

template <> struct EnumNames<haylen::ui::GridColumns::Pin> : EnumTable<haylen::ui::GridColumns::Pin> {
    static constexpr std::array<Entry, 2> kNames{{{"none", Value::None}, {"start", Value::Start}}};
};

} // namespace haylen::core
