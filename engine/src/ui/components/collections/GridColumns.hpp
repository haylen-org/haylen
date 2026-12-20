#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/ui/Alignment.hpp"
#include "haylen/ui/Invalidation.hpp"
#include "haylen/ui/editing/TextValue.hpp"

namespace haylen::ui {

class Context;
class InteractionState;
class Painter;
class PropertyReader;

// The columns of a data grid or a tree table: the value of an item that each one shows, its title and its width, the type of the rows that they generate for the collection and the header that names them above the rows. Columns with a width keep it and the others share the rest, in the header and in the rows alike.
class GridColumns final {
  public:
    struct Column {
        std::string key;
        TextValue text;
        std::optional<float> width;
        Alignment align = Alignment::Start;
        bool sortable = true;
    };

    // The field of an item of a tree table that holds the room before its first column, which no item of the app names, since the names that start with `#` belong to the engine.
    static constexpr std::string_view kIndentField = "#indent";

    // Reads the property `columns` of the kind, whose columns take the key `sortable` when the kind sorts its rows.
    void read(PropertyReader& reader, std::string_view name, Invalidation what, bool sorts);
    [[nodiscard]] core::Json write(bool sorts) const;

    // Returns the types of the collection: the one type `row`, an interactive row whose cells are labels that show the values of the columns, with the room of `kIndentField` before the first column when the rows are indented.
    [[nodiscard]] core::Json buildTypes(bool indented) const;

    [[nodiscard]] std::size_t size() const noexcept {
        return columns.size();
    }
    [[nodiscard]] const Column& get(std::size_t column) const noexcept {
        return columns[column];
    }
    [[nodiscard]] std::optional<std::size_t> find(std::string_view key) const noexcept;

    [[nodiscard]] static float getHeaderHeight(Context& context);

    // Returns where a column lies across an area as wide as the rows, from the side the UI starts.
    [[nodiscard]] math::Rect getColumn(Context& context, std::size_t column, const math::Rect& area) const;

    // Paints the titles of the columns over a line along the bottom of the header, with the arrow of the column the rows are sorted by.
    void paintHeader(Painter& painter, Context& context, const math::Rect& header, std::optional<std::size_t> sorted, bool descending) const;

    // Paints the surface of the state of each column of the header under its title.
    void paintHeaderHighlight(Painter& painter, Context& context, const math::Rect& header, const std::vector<InteractionState>& states) const;

  private:
    static constexpr float kMaxWidth = 10000.0F;

    [[nodiscard]] float getSharedWidth(float total) const noexcept;
    [[nodiscard]] core::Json buildCell(const Column& column, bool indented) const;

    std::vector<Column> columns;
};

} // namespace haylen::ui
