#include "ui/components/collections/Table.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/GridColumns.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

void Table::describe(KindBuilder<Table>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Table").parts({"header", "item"}).event<Selected>();
    builder.custom<&Table::readColumns, &Table::writeColumns>("columns", {.invalidation = measured});
    builder.custom<&Table::readRows, &Table::writeRows>("rows", {.invalidation = measured});
    builder.property<&Table::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

// A row holds at most one cell per column, and a row with fewer cells leaves the last columns empty.
void Table::completeProperties(const PropertyReader& reader) {
    for (const Row& row : rows) {
        if (row.cells.size() > columns.size()) {
            reader.fail(reader.has("rows") ? "rows" : "columns", "gives the row \"" + row.id + "\" " + std::to_string(row.cells.size()) + " cells for " + std::to_string(columns.size()) + " columns");
        }
    }
}

// A table fills the width it gets, and an unbounded width, such as the one of a horizontal scroll, gives every shared column the width of the widest of them.
math::Vec2 Table::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
    const float availableWidth = constraints.getAvailableWidth();
    return {availableWidth < Constraints::kUnbounded ? availableWidth : measureWidth(context), height * 0.75F + height * static_cast<float>(rows.size())};
}

void Table::render(Context& context, const math::Rect2D& bounds) {
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
    const float header = height * 0.75F;
    followSideways(context, bounds);

    const float top = bounds.y + header;
    const RowWindow::Reach reach = RowWindow::getReach(context);
    const auto count = static_cast<double>(rows.size());
    const auto first = static_cast<std::size_t>(std::clamp(std::floor(static_cast<double>(reach.top - top) / height), 0.0, count));
    const auto last = static_cast<std::size_t>(std::clamp(std::ceil(static_cast<double>(reach.bottom - top) / height), 0.0, count));
    window.choose(first, last, rows.size(), {window.findFocused(rows.size(), [this](std::size_t index) -> std::string_view { return rows[index].id; })});

    shown.begin();
    window.begin();
    for (const std::size_t index : window.getRows()) {
        drawRow(context, index, {bounds.x, top + height * static_cast<float>(index), bounds.width, height});
    }

    window.end();
    if (shown.commit()) {
        invalidatePaint();
    }
}

void Table::drawRow(Context& context, std::size_t index, const math::Rect2D& area) {
    const Row& entry = rows[index];
    context.pushId(entry.id.c_str());
    const Widgets::Interaction state = ListRow::interact(context, area);
    addPart(context, state.id, entry, area);
    context.nameItem(entry.id, area);
    context.popId();
    window.note(context, state.id, index, entry.id);

    // A row out of view still takes the focus, and only its cells are left unpainted.
    if (Widgets::isVisible(context, area)) {
        shown.show(index, state);
    }

    if (state.clicked) {
        selected = entry.id;
        invalidatePaint();
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = entry.id, .clicks = state.clicks});
    }
}

// Columns run from the right in a right-to-left UI, and columns that do not fit fade along the edges past which they continue.
void Table::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
    const float header = height * 0.75F;
    const float padding = context.getMetric(Theme::Metric::RowPadding);
    static_cast<void>(placeColumns(context, bounds.width));

    // The line lies inside the header, so the highlight of a selected first row shows whole under it.
    const float border = context.getMetric(Theme::Metric::BorderWidth);
    Widgets::line(painter, {bounds.x, bounds.y + header - border}, {bounds.getRight(), bounds.y + header - border}, border, context.getColor(Theme::Color::Border));

    const bool scrolls = sideways.getMaximum() > 0.0;
    const std::optional<graphics2d::Renderer2D::Fade> fade = scrolls ? sideways.getFade(context, bounds) : std::nullopt;
    if (scrolls) {
        painter.pushClip(bounds);
    }

    if (fade) {
        painter.pushFade(bounds, *fade);
    }

    const float start = bounds.x - paintedOffset;
    float x = start;
    for (std::size_t column = 0; column < columns.size(); ++column) {
        const math::Rect2D cell = context.mirror({x + padding, bounds.y, widths[column] - padding * 2.0F, header}, bounds);
        Typography::drawAligned(painter, context, Theme::Font::Caption, cell, context.getColor(Theme::Color::TextMuted), context.getText(columns[column].text), columns[column].align);
        x += widths[column];
    }

    for (const std::size_t index : shown.getRows()) {
        const Row& entry = rows[index];
        const math::Rect2D area{bounds.x, bounds.y + header + height * static_cast<float>(index), bounds.width, height};
        const std::size_t filled = std::min(columns.size(), entry.cells.size());
        x = start;
        for (std::size_t column = 0; column < filled; ++column) {
            const math::Rect2D cell = context.mirror({x + padding, area.y, widths[column] - padding * 2.0F, height}, area);
            Typography::drawAligned(painter, context, Theme::Font::Body, cell, context.getColor(Theme::Color::Text), context.getText(entry.cells[column]), columns[column].align);
            x += widths[column];
        }
    }

    if (fade) {
        painter.popFade();
    }

    if (scrolls) {
        painter.popClip();
    }
}

void Table::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
    const float header = height * 0.75F;
    for (const std::size_t index : shown.getRows()) {
        const math::Rect2D area{bounds.x, bounds.y + header + height * static_cast<float>(index), bounds.width, height};
        const std::array<float, 4> radii = ListRow::getRadii(context, area.translated(paintContext.getOffset()));
        ListRow::paintHighlight(painter, context, area, shown.getState(index), rows[index].id == selected, radii);
    }
}

void Table::readColumns(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    std::vector<Column> parsed;
    for (const core::Json& entry : *value) {
        if (!entry.is_object()) {
            reader.fail(name, "must hold objects");
        }

        core::JsonValidator::requireKnownKeys(entry, {"text", "width", "align"}, "\"table.columns\"");
        Column column;
        if (const auto text = entry.find("text"); text != entry.end()) {
            column.text = TextValue::fromJson(*text, "table.columns.text");
        }

        if (const auto width = entry.find("width"); width != entry.end()) {
            if (!width->is_number() || !(width->get<double>() >= 0.0 && width->get<double>() <= 10000.0)) {
                reader.fail(name, "has a width that is not a number from 0 to 10000");
            }

            column.width = core::JsonNumber::toFloat(*width);
        }

        if (const auto align = entry.find("align"); align != entry.end()) {
            const std::optional<Alignment> found = align->is_string() ? core::EnumNames<Alignment>::fromName(align->get_ref<const std::string&>()) : std::nullopt;
            if (!found || std::ranges::find(Typography::kAlignments, *found) == Typography::kAlignments.end()) {
                reader.fail(name, "has an \"align\" other than \"start\", \"center\" or \"end\"");
            }

            column.align = *found;
        }

        parsed.push_back(std::move(column));
    }

    columns = std::move(parsed);
}

core::Json Table::writeColumns(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Column& column : columns) {
        core::Json entry{{"text", PropertyWriter::toJson(column.text)}, {"align", PropertyWriter::toChoice(column.align)}};
        if (column.width) {
            entry["width"] = PropertyWriter::toJson(*column.width);
        }

        list.push_back(std::move(entry));
    }

    return list;
}

void Table::readRows(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    std::vector<Row> parsed;
    std::set<std::string, std::less<>> ids;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("id") || !entry.at("id").is_string() || !entry.contains("cells") || !PropertyReader::isList(entry.at("cells"))) {
            reader.fail(name, "must hold objects with an id and a list of cells");
        }

        core::JsonValidator::requireKnownKeys(entry, {"id", "cells"}, "\"table.rows\"");
        Row row{.id = entry.at("id").get<std::string>(), .cells = {}};
        if (!ids.insert(row.id).second) {
            reader.fail(name, "uses the row id \"" + row.id + "\" more than once");
        }

        for (const core::Json& cell : entry.at("cells")) {
            row.cells.push_back(TextValue::fromJson(cell, "table.rows.cells"));
        }

        parsed.push_back(std::move(row));
    }

    rows = std::move(parsed);
}

core::Json Table::writeRows(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Row& row : rows) {
        core::Json cells = core::Json::array();
        for (const TextValue& cell : row.cells) {
            cells.push_back(PropertyWriter::toJson(cell));
        }

        core::Json entry{{"id", row.id}, {"cells", std::move(cells)}};
        list.push_back(std::move(entry));
    }

    return list;
}

float Table::measureWidth(Context& context) const {
    float fixed = 0.0F;
    float widest = 0.0F;
    std::size_t shared = 0;
    for (std::size_t column = 0; column < columns.size(); ++column) {
        if (columns[column].width) {
            fixed += *columns[column].width * context.getWidthGrowth();
            continue;
        }

        ++shared;
        widest = std::max(widest, measureTitle(context, columns[column]));
        for (const Row& row : rows) {
            if (column < row.cells.size()) {
                widest = std::max(widest, Typography::measure(context, Theme::Font::Body, context.getText(row.cells[column])).x + context.getMetric(Theme::Metric::RowPadding) * 2.0F);
            }
        }
    }

    return fixed + widest * static_cast<float>(shared);
}

float Table::measureTitle(Context& context, const Column& column) const {
    const std::string_view title = context.getText(column.text);
    return title.empty() ? 0.0F : Typography::measure(context, Theme::Font::Caption, title).x + context.getMetric(Theme::Metric::RowPadding) * 2.0F;
}

float Table::placeColumns(Context& context, float total) {
    const float growth = context.getWidthGrowth();
    float fixed = 0.0F;
    minimums.clear();
    widths.clear();
    for (const Column& column : columns) {
        widths.push_back(column.width.value_or(0.0F) * growth);
        fixed += widths.back();
        if (!column.width) {
            minimums.push_back(measureTitle(context, column));
        }
    }

    const float share = GridColumns::shareRoom(total - fixed, minimums);
    float sum = fixed;
    std::size_t next = 0;
    for (std::size_t column = 0; column < columns.size(); ++column) {
        if (!columns[column].width) {
            widths[column] = std::max(share, minimums[next]);
            sum += widths[column];
            ++next;
        }
    }

    return sum;
}

// The columns move on the pixels of the screen. A table whose columns fit takes no part in the gestures sideways.
void Table::followSideways(Context& context, const math::Rect2D& bounds) {
    const std::optional<FocusDirection> direction = takeFocusDirection(context);
    const double hidden = std::max(0.0, static_cast<double>(placeColumns(context, bounds.width)) - static_cast<double>(bounds.width));
    sideways.setRange(hidden > kFitSlack ? hidden : 0.0, bounds.width);
    if (sideways.getMaximum() > 0.0) {
        sideways.follow(context, context.getId("##sideways"), bounds, std::nullopt);
        if (direction) {
            sideways.step(context, *direction);
        }
    } else if (sideways.getOffset() != 0.0) {
        sideways.jumpTo(0.0);
    }

    const float offset = LayoutContext(context).roundX(static_cast<float>(sideways.getOffset()));
    if (offset != paintedOffset) {
        paintedOffset = offset;
        invalidatePaint();
    }
}

GestureInterest Table::getGestureInterest(const PointerEvent& down) const {
    GestureInterest interest = Component::getGestureInterest(down);
    interest.scrollsHorizontally = sideways.getMaximum() > 0.0;
    interest.gliding = sideways.isGliding();
    return interest;
}

// While the accessibility tree is enabled, every row reads as an element of the table, its cells separated by commas, with whether it is selected.
void Table::addPart(Context& context, ItemStack::Id row, const Row& entry, const math::Rect2D& area) const {
    if (!context.getAccessibility().isEnabled()) {
        return;
    }

    std::string& label = context.getFrameText();
    for (const TextValue& cell : entry.cells) {
        const std::string_view text = context.getText(cell);
        if (text.empty()) {
            continue;
        }

        if (!label.empty()) {
            label.append(", ");
        }

        label.append(text);
    }

    const std::uint8_t states = entry.id == selected ? platform::AccessibilityElement::Selected : 0;
    context.getAccessibility().addPart(context, row, area, platform::AccessibilityElement::Role::Button, label, states);
}

bool Table::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    return true;
}

} // namespace haylen::ui
