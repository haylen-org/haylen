#include "ui/components/collections/GridColumns.hpp"

#include <algorithm>
#include <array>
#include <set>
#include <string>
#include <utility>

#include <imgui.h>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

void GridColumns::read(PropertyReader& reader, std::string_view name, Invalidation what, bool sorts) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    const std::string where = "\"" + reader.getQualifiedName(name) + "\"";
    std::vector<Column> parsed;
    std::set<std::string, std::less<>> keys;
    for (const core::Json& entry : *value) {
        if (!entry.is_object() || !entry.contains("key") || !entry.at("key").is_string() || entry.at("key").get_ref<const std::string&>().empty()) {
            reader.fail(name, "must hold objects with a non-empty string key");
        }

        if (sorts) {
            core::JsonValidator::requireKnownKeys(entry, {"key", "text", "width", "align", "sortable"}, where);
        } else {
            core::JsonValidator::requireKnownKeys(entry, {"key", "text", "width", "align"}, where);
        }

        Column column{.key = entry.at("key").get<std::string>(), .text = {}, .width = std::nullopt, .align = Alignment::Start, .sortable = sorts};
        if (column.key.starts_with('#')) {
            reader.fail(name, "uses the key \"" + column.key + "\", but keys that start with \"#\" belong to the engine");
        }

        if (!keys.insert(column.key).second) {
            reader.fail(name, "uses the key \"" + column.key + "\" more than once");
        }

        if (const auto text = entry.find("text"); text != entry.end()) {
            column.text = TextValue::fromJson(*text, reader.getQualifiedName(name) + ".text");
        }

        if (const auto width = entry.find("width"); width != entry.end()) {
            if (!width->is_number() || !(width->get<double>() >= 0.0 && width->get<double>() <= kMaxWidth)) {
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

        if (const auto sortable = entry.find("sortable"); sortable != entry.end()) {
            if (!sortable->is_boolean()) {
                reader.fail(name, "has a \"sortable\" that is not a boolean");
            }

            column.sortable = sortable->get<bool>();
        }

        parsed.push_back(std::move(column));
    }

    columns = std::move(parsed);
}

core::Json GridColumns::write(bool sorts) const {
    core::Json list = core::Json::array();
    for (const Column& column : columns) {
        core::Json entry{{"key", column.key}, {"text", PropertyWriter::toJson(column.text)}, {"align", PropertyWriter::toChoice<Alignment>(column.align, Typography::kAlignments)}};
        if (column.width) {
            entry["width"] = PropertyWriter::toJson(*column.width);
        }

        if (sorts) {
            entry["sortable"] = column.sortable;
        }

        list.push_back(std::move(entry));
    }

    return list;
}

std::optional<std::size_t> GridColumns::find(std::string_view key) const noexcept {
    const auto found = std::ranges::find(columns, key, &Column::key);
    return found == columns.end() ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(found - columns.begin()));
}

// The cells pad their text by the spaces of the theme that the header pads its titles by, so a title stands over the values of its column.
core::Json GridColumns::buildTypes(bool indented) const {
    core::Json cells = core::Json::array();
    for (std::size_t column = 0; column < columns.size(); ++column) {
        cells.push_back(buildCell(columns[column], indented && column == 0));
    }

    core::Json row{{"kind", "row"}, {"gap", 0}, {"children", std::move(cells)}};
    return core::Json{{"row", {{"template", std::move(row)}, {"interactive", true}}}};
}

// A column with a width keeps it, and the others grow from nothing to equal shares of the rest. The first cell of an indented row holds the room of the depth of its item before its label.
core::Json GridColumns::buildCell(const Column& column, bool indented) const {
    core::Json label{{"kind", "label"}, {"part", column.key}, {"bind", {{"text", column.key}}}, {"wrap", false}, {"textAlign", PropertyWriter::toChoice<Alignment>(column.align, Typography::kAlignments)}, {"style", {{"padding", {"space.small", "space.medium"}}}}};
    core::Json cell = std::move(label);
    if (indented) {
        cell["grow"] = 1;
        cell["width"] = 0;
        core::Json indent{{"kind", "spacer"}, {"width", 0}, {"bind", {{"width", kIndentField}}}};
        cell = core::Json{{"kind", "row"}, {"gap", 0}, {"children", {std::move(indent), std::move(cell)}}};
    }

    if (column.width) {
        cell["width"] = *column.width;
    } else {
        cell["width"] = 0;
        cell["grow"] = 1;
    }

    return cell;
}

float GridColumns::getHeaderHeight(Context& context) {
    return context.getMetric(Theme::Metric::ListRowHeight) * 0.75F;
}

float GridColumns::getSharedWidth(float total) const noexcept {
    float fixed = 0.0F;
    std::size_t shared = 0;
    for (const Column& column : columns) {
        fixed += column.width.value_or(0.0F);
        shared += column.width ? 0U : 1U;
    }

    return shared == 0 ? 0.0F : std::max(0.0F, total - fixed) / static_cast<float>(shared);
}

math::Rect GridColumns::getColumn(Context& context, std::size_t column, const math::Rect& area) const {
    const float shared = getSharedWidth(area.width);
    float x = area.x;
    for (std::size_t before = 0; before < column; ++before) {
        x += columns[before].width.value_or(shared);
    }

    return context.mirror({x, area.y, columns[column].width.value_or(shared), area.height}, area);
}

// The title leaves the room of the arrow at the end of its column, so a title and its arrow never cover each other.
void GridColumns::paintHeader(Painter& painter, Context& context, const math::Rect& header, std::optional<std::size_t> sorted, bool descending) const {
    const float padding = context.getLength(Theme::Length::SpaceMedium);
    const float arrowSize = context.getMetric(Theme::Metric::IconSize);
    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    for (std::size_t column = 0; column < columns.size(); ++column) {
        const math::Rect cell = getColumn(context, column, header);
        const float arrowRoom = columns[column].sortable ? arrowSize : 0.0F;
        const math::Rect text = context.mirror({cell.x + padding, cell.y, std::max(0.0F, cell.width - padding * 2.0F - arrowRoom), cell.height}, cell);
        Typography::drawAligned(painter, context, Theme::Font::Caption, text, muted, context.getText(columns[column].text), columns[column].align);

        if (sorted == column) {
            const math::Rect arrow = context.mirror({cell.getRight() - padding - arrowSize, cell.y, arrowSize, cell.height}, cell);
            Widgets::arrow(painter, context, arrow.getCenter(), arrowSize * 0.3F, descending ? ImGuiDir_Down : ImGuiDir_Up, context.getColor(Theme::Color::Text));
        }
    }

    const float border = context.getMetric(Theme::Metric::BorderWidth);
    Widgets::line(painter, {header.x, header.getBottom() - border}, {header.getRight(), header.getBottom() - border}, border, context.getColor(Theme::Color::Border));
}

void GridColumns::paintHeaderHighlight(Painter& painter, Context& context, const math::Rect& header, const std::vector<InteractionState>& states) const {
    for (std::size_t column = 0; column < columns.size() && column < states.size(); ++column) {
        const math::Rect cell = getColumn(context, column, header);
        ListRow::paintHighlight(painter, context, cell, states[column], false, ListRow::getRadii(context, cell));
    }
}

} // namespace haylen::ui
