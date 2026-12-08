#include "ui/components/collections/Table.hpp"

#include <algorithm>
#include <cstdint>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include <imgui.h>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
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

void Table::render(Context& context, const math::Rect& bounds) {
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
    const float header = height * 0.75F;
    const float flexible = getFlexibleWidth(bounds.width);

    // Columns run from the right in a right-to-left UI.
    float x = bounds.x;
    for (std::size_t column = 0; column < columns.size(); ++column) {
        const float width = columns[column].width.value_or(flexible);
        const math::Rect cell = context.mirror({x + context.getMetric(Theme::Metric::RowPadding), bounds.y, width - context.getMetric(Theme::Metric::RowPadding) * 2.0F, header}, bounds);
        Typography::drawAligned(context, Theme::Font::Caption, cell, context.getColor(Theme::Color::TextMuted), context.getText(columns[column].text), columns[column].align);
        x += width;
    }

    Widgets::line(context, {bounds.x, bounds.y + header}, {bounds.getRight(), bounds.y + header}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));

    for (std::size_t index = 0; index < rows.size(); ++index) {
        const Row& entry = rows[index];
        const math::Rect area{bounds.x, bounds.y + header + height * static_cast<float>(index), bounds.width, height};
        ImGui::PushID(entry.id.c_str());
        const Widgets::Interaction state = ListRow::draw(context, area, entry.id == selected);
        addPart(context, entry, area);
        ImGui::PopID();

        // A row scrolled out of view still takes the focus and the pointer, and only its cells are left undrawn.
        const std::size_t shown = Widgets::isVisible(context, area) ? std::min(columns.size(), entry.cells.size()) : 0;
        x = bounds.x;
        for (std::size_t column = 0; column < shown; ++column) {
            const float width = columns[column].width.value_or(flexible);
            const math::Rect cell = context.mirror({x + context.getMetric(Theme::Metric::RowPadding), area.y, width - context.getMetric(Theme::Metric::RowPadding) * 2.0F, height}, area);
            Typography::drawAligned(context, Theme::Font::Body, cell, context.getColor(Theme::Color::Text), context.getText(entry.cells[column]), columns[column].align);
            x += width;
        }

        if (state.clicked) {
            selected = entry.id;
            context.playSound(Theme::Sound::Press);
            context.emit(*this, Selected{.item = entry.id});
        }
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
            const auto found = align->is_string() ? std::ranges::find(Typography::kAlignments, align->get<std::string>(), &std::pair<std::string_view, Alignment>::first) : Typography::kAlignments.end();
            if (found == Typography::kAlignments.end()) {
                reader.fail(name, "has an \"align\" other than \"start\", \"center\" or \"end\"");
            }

            column.align = found->second;
        }

        parsed.push_back(std::move(column));
    }

    columns = std::move(parsed);
}

core::Json Table::writeColumns(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Column& column : columns) {
        core::Json entry{{"text", PropertyWriter::toJson(column.text)}, {"align", PropertyWriter::toChoice<Alignment>(column.align, Typography::kAlignments)}};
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
            fixed += *columns[column].width;
            continue;
        }

        ++shared;
        widest = std::max(widest, Typography::measure(context, Theme::Font::Caption, context.getText(columns[column].text)).x + context.getMetric(Theme::Metric::RowPadding) * 2.0F);
        for (const Row& row : rows) {
            if (column < row.cells.size()) {
                widest = std::max(widest, Typography::measure(context, Theme::Font::Body, context.getText(row.cells[column])).x + context.getMetric(Theme::Metric::RowPadding) * 2.0F);
            }
        }
    }

    return fixed + widest * static_cast<float>(shared);
}

float Table::getFlexibleWidth(float total) const {
    float fixed = 0.0F;
    std::size_t flexible = 0;
    for (const Column& column : columns) {
        if (column.width) {
            fixed += *column.width;
        } else {
            ++flexible;
        }
    }

    return flexible > 0 ? std::max(0.0F, total - fixed) / static_cast<float>(flexible) : 0.0F;
}

// While the accessibility tree is enabled, every row reads as an element of the table, its cells separated by commas, with whether it is selected.
void Table::addPart(Context& context, const Row& entry, const math::Rect& area) const {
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
    context.getAccessibility().addPart(context, ImGui::GetItemID(), area, platform::AccessibilityElement::Role::Button, label, states);
}

bool Table::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    return true;
}

} // namespace haylen::ui
