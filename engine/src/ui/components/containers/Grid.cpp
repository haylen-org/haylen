#include "ui/components/containers/Grid.hpp"

#include <algorithm>
#include <cmath>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"

namespace haylen::ui {

void Grid::describe(KindBuilder<Grid>& builder) {
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("Grid");
    builder.custom<&Grid::readColumns, &Grid::writeColumns>("columns", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Grid::minColumnWidth>("minColumnWidth", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxLength, .flags = animated});
    builder.property<&Grid::gap>("gap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxLength, .flags = {.inspect = true}});
    builder.property<&Grid::rowGap>("rowGap", {.invalidation = Invalidation::kLayout, .minimum = 0.0, .maximum = kMaxLength, .flags = {.inspect = true}});
    builder.property<&Grid::padding>("padding", {.invalidation = Invalidation::kLayout});
    builder.choice<&Grid::alignItems>("alignItems", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

// Only columns that the app names bound the count that a minimum column width fits, so the property reads back only once the app named it.
void Grid::readColumns(PropertyReader& reader, std::string_view name, Invalidation what) {
    if (!reader.has(name)) {
        return;
    }

    reader.read(name, what, columns, 1, kMaxColumns);
    columnsSet = true;
}

core::Json Grid::writeColumns(std::string_view) const {
    return columnsSet ? PropertyWriter::toJson(columns) : core::Json();
}

float Grid::getGap(Context& context) const {
    return gap.value_or(context.getMetric(Theme::Metric::ItemSpacing));
}

float Grid::getRowGap(Context& context) const {
    return rowGap.value_or(getGap(context));
}

Alignment Grid::getChildAlignment(const Component& child) const noexcept {
    return child.getCommon().align.value_or(alignItems.value_or(child.getAlignment()));
}

// A minimum column width fits as many columns as cells of that width, at most `columns` when it is set, and an unbounded width keeps the column count.
std::size_t Grid::countColumns(Context& context, float width) const {
    if (minColumnWidth <= 0.0F || width >= Constraints::kUnbounded) {
        return static_cast<std::size_t>(columns);
    }

    const float spacing = getGap(context);
    const float fitting = std::floor((width + spacing) / (minColumnWidth + spacing));
    const auto limit = static_cast<float>(columnsSet ? columns : kMaxColumns);
    return static_cast<std::size_t>(std::clamp(fitting, 1.0F, limit));
}

math::Insets Grid::getContentPadding(Context& context) const {
    return getStylePadding() + padding.resolve(context.isRightToLeft());
}

math::Vec2 Grid::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float inner = std::max(0.0F, constraints.getAvailableWidth() - padding.getHorizontal());
    const std::size_t count = countColumns(context, inner);
    static_cast<void>(measureRows(layout, inner));
    float height = 0.0F;
    for (const float row : rows) {
        height += row;
    }

    height += rows.empty() ? 0.0F : getRowGap(context) * static_cast<float>(rows.size() - 1);
    const auto across = static_cast<float>(std::min<std::size_t>(count, static_cast<std::size_t>(std::ranges::distance(getLayoutChildren()))));
    const float width = across > 0.0F ? widest * across + getGap(context) * (across - 1.0F) : 0.0F;
    return {width + padding.getHorizontal(), height + padding.getVertical()};
}

// Cells fill every row from its start, the right in a right-to-left UI, and every child sits in its cell by its alignment in both directions. Cells share no line, so the alignment by baseline places a child at the start of its cell.
void Grid::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const math::Rect2D inner = bounds.inset(padding.resolve(context.isRightToLeft()));
    const std::size_t count = countColumns(context, inner.width);
    const float cell = measureRows(layout, inner.width);
    float y = inner.y;
    std::size_t index = 0;
    for (Component* child : getLayoutChildren()) {
        const std::size_t row = index / count;
        const std::size_t column = index % count;
        if (column == 0 && row > 0) {
            y += rows[row - 1] + getRowGap(context);
        }

        ++index;

        const float height = rows[row];
        const math::Rect2D area = context.mirror({inner.x + (cell + getGap(context)) * static_cast<float>(column), y, cell, height}, inner);
        const Alignment alignment = getChildAlignment(*child);
        if (alignment == Alignment::Stretch) {
            child->arrange(layout, {std::floor(area.x), std::floor(area.y), std::min(child->clampWidth(cell), cell), std::min(child->clampHeight(height), height)});
            continue;
        }

        const math::Vec2 size = math::Vec2::min(child->measure(layout, Constraints::forWidth(cell)), area.getSize());
        child->arrange(layout, {std::floor(context.alignHorizontally(alignment, area.x, cell, size.x)), std::floor(align(alignment, area.y, height, size.y)), size.x, size.y});
    }
}

void Grid::render(Context& context, const math::Rect2D&) {
    drawChildren(context);
}

// An unbounded width, such as the one of a horizontal scroll, stays unbounded for the cells, so every child measures at its natural width.
float Grid::measureRows(LayoutContext& layout, float width) {
    Context& context = layout.getContext();
    const std::size_t count = countColumns(context, width);
    const auto across = static_cast<float>(count);
    const float cell = width < Constraints::kUnbounded ? std::max(0.0F, (width - getGap(context) * (across - 1.0F)) / across) : width;
    rows.clear();
    widest = 0.0F;
    std::size_t index = 0;
    for (Component* child : getLayoutChildren()) {
        const math::Vec2 size = child->measure(layout, Constraints::forWidth(cell));
        const std::size_t row = index / count;
        ++index;

        if (row >= rows.size()) {
            rows.push_back(0.0F);
        }

        rows[row] = std::max(rows[row], size.y);
        widest = std::max(widest, size.x);
    }

    return cell;
}

} // namespace haylen::ui
