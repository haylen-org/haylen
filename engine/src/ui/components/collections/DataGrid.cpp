#include "ui/components/collections/DataGrid.hpp"

#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"

namespace haylen::ui {

DataGrid::DataGrid() : GridCollection(true, false) {}

void DataGrid::describe(KindBuilder<DataGrid>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("DataGrid").parts({"header", "cell", "scrollbar"});
    describeBehavior(builder);
    describeColumns(builder);
    builder.event<Sorted>();
    builder.property<&DataGrid::sortColumn>("sortColumn", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&DataGrid::sortDescending>("sortDescending", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected});
}

// The column the rows are sorted by must be one of the columns.
void DataGrid::completeProperties(const PropertyReader& reader) {
    GridCollection::completeProperties(reader);
    if (!sortColumn.empty() && !getColumns().find(sortColumn)) {
        reader.fail(reader.has("sortColumn") ? "sortColumn" : "columns", "names the column \"" + sortColumn + "\", which \"columns\" does not hold");
    }
}

std::optional<GridCollection::Sort> DataGrid::getSort() const {
    const std::optional<std::size_t> column = sortColumn.empty() ? std::nullopt : getColumns().find(sortColumn);
    if (!column) {
        return std::nullopt;
    }

    return Sort{.column = *column, .descending = sortDescending};
}

// A press asks for the rows from the lowest value first, or from the highest when they already go from the lowest by that column.
void DataGrid::sortBy(Context& context, std::size_t column) {
    const std::optional<Sort> sort = getSort();
    const bool descending = sort && sort->column == column && !sort->descending;
    context.emit(*this, Sorted{.column = getColumns().get(column).key, .descending = descending});
}

} // namespace haylen::ui
