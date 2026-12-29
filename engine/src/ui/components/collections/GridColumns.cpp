#include "ui/components/collections/GridColumns.hpp"

#include <algorithm>
#include <cmath>
#include <numeric>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>

#include "haylen/core/JsonNumber.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/SidewaysScroll.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

void GridColumns::read(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list");
    }

    std::vector<Column> parsed;
    std::set<std::string, std::less<>> keys;
    for (const core::Json& entry : *value) {
        Column column = readColumn(reader, name, entry, editing);
        if (!keys.insert(column.key).second) {
            reader.fail(name, "uses the key \"" + column.key + "\" more than once");
        }

        parsed.push_back(std::move(column));
    }

    columns = std::move(parsed);
    arrange();
}

GridColumns::Column GridColumns::readColumn(const PropertyReader& reader, std::string_view name, const core::Json& entry, bool editing) {
    if (!entry.is_object() || !entry.contains("key") || !entry.at("key").is_string() || entry.at("key").get_ref<const std::string&>().empty()) {
        reader.fail(name, "must hold objects with a non-empty string key");
    }

    const std::string where = reader.getQualifiedName(name);
    if (editing) {
        core::JsonValidator::requireKnownKeys(entry, {"key", "text", "width", "minWidth", "align", "resizable", "movable", "pin", "filterable", "sortable", "type", "editable", "options"}, "\"" + where + "\"");
    } else {
        core::JsonValidator::requireKnownKeys(entry, {"key", "text", "width", "minWidth", "align", "resizable", "movable", "pin", "filterable"}, "\"" + where + "\"");
    }

    Column column{.key = entry.at("key").get<std::string>(), .text = {}, .sortable = editing};
    if (column.key.starts_with('#')) {
        reader.fail(name, "uses the key \"" + column.key + "\", but keys that start with \"#\" belong to the engine");
    }

    if (const auto text = entry.find("text"); text != entry.end()) {
        column.text = TextValue::fromJson(*text, where + ".text");
    }

    // clang-format off
    const auto readWidth = [&](std::string_view key, std::string_view what) -> std::optional<float> {
        const auto found = entry.find(key);
        if (found == entry.end()) {
            return std::nullopt;
        }

        if (!found->is_number() || !(found->get<double>() >= 0.0 && found->get<double>() <= kMaxWidth)) {
            reader.fail(name, "has " + std::string(what) + " that is not a number from 0 to 10000");
        }

        return core::JsonNumber::toFloat(*found);
    };
    const auto readFlag = [&](std::string_view key, bool& flag) {
        const auto found = entry.find(key);
        if (found == entry.end()) {
            return;
        }

        if (!found->is_boolean()) {
            reader.fail(name, "gives \"" + std::string(key) + "\" a value that is not a boolean");
        }

        flag = found->get<bool>();
    };
    // clang-format on

    column.width = readWidth("width", "a width");
    column.minWidth = readWidth("minWidth", "a minimum width").value_or(0.0F);
    readFlag("sortable", column.sortable);
    readFlag("resizable", column.resizable);
    readFlag("movable", column.movable);
    readFlag("filterable", column.filterable);
    readFlag("editable", column.editable);

    if (const auto type = entry.find("type"); type != entry.end()) {
        const std::optional<Type> found = type->is_string() ? core::EnumNames<Type>::fromName(type->get_ref<const std::string&>()) : std::nullopt;
        if (!found) {
            reader.fail(name, "has a \"type\" other than \"text\", \"number\", \"check\" or \"choice\"");
        }

        column.type = *found;
        column.align = column.type == Type::Number ? Alignment::End : Alignment::Start;
    }

    if (const auto align = entry.find("align"); align != entry.end()) {
        const std::optional<Alignment> found = align->is_string() ? core::EnumNames<Alignment>::fromName(align->get_ref<const std::string&>()) : std::nullopt;
        if (!found || std::ranges::find(Typography::kAlignments, *found) == Typography::kAlignments.end()) {
            reader.fail(name, "has an \"align\" other than \"start\", \"center\" or \"end\"");
        }

        column.align = *found;
    }

    if (const auto pin = entry.find("pin"); pin != entry.end()) {
        const std::optional<Pin> found = pin->is_string() ? core::EnumNames<Pin>::fromName(pin->get_ref<const std::string&>()) : std::nullopt;
        if (!found) {
            reader.fail(name, "has a \"pin\" other than \"start\" or \"none\"");
        }

        column.pinned = *found == Pin::Start;
    }

    if (column.pinned && !column.width) {
        reader.fail(name, "pins the column \"" + column.key + "\", which needs a width");
    }

    if (const auto options = entry.find("options"); options != entry.end()) {
        if (column.type != Type::Choice) {
            reader.fail(name, "gives options to the column \"" + column.key + "\", which is not a choice column");
        }

        if (!PropertyReader::isList(*options) || !std::ranges::all_of(*options, &core::Json::is_string)) {
            reader.fail(name, "gives the column \"" + column.key + "\" options that are not a list of strings");
        }

        for (const core::Json& option : *options) {
            column.options.push_back(option.get<std::string>());
        }
    }

    if (column.type == Type::Choice && column.options.empty()) {
        reader.fail(name, "gives the choice column \"" + column.key + "\" no options");
    }

    return column;
}

core::Json GridColumns::write() const {
    core::Json list = core::Json::array();
    for (const Column& column : columns) {
        core::Json entry{{"key", column.key}, {"text", PropertyWriter::toJson(column.text)}, {"minWidth", PropertyWriter::toJson(column.minWidth)}, {"align", PropertyWriter::toChoice(column.align)}, {"resizable", column.resizable}, {"movable", column.movable}, {"pin", PropertyWriter::toChoice(column.pinned ? Pin::Start : Pin::None)}, {"filterable", column.filterable}};
        if (column.width) {
            entry["width"] = PropertyWriter::toJson(*column.width);
        }

        if (editing) {
            entry["sortable"] = column.sortable;
            entry["type"] = PropertyWriter::toChoice(column.type);
            entry["editable"] = column.editable;
        }

        if (column.type == Type::Choice) {
            entry["options"] = column.options;
        }

        list.push_back(std::move(entry));
    }

    return list;
}

std::optional<std::size_t> GridColumns::find(std::string_view key) const noexcept {
    const auto found = std::ranges::find(columns, key, &Column::key);
    return found == columns.end() ? std::nullopt : std::optional<std::size_t>(static_cast<std::size_t>(found - columns.begin()));
}

bool GridColumns::hasFilters() const noexcept {
    return std::ranges::any_of(columns, &Column::filterable);
}

void GridColumns::resize(std::size_t column, float width) {
    columns[column].width = std::clamp(width / growth, getLeastWidth(column), kMaxWidth);
    arrange();
}

float GridColumns::getLeastWidth(std::size_t column) const noexcept {
    return std::max(kMinResize, columns[column].minWidth);
}

// The columns keep the order they show in, so the list that the grid writes back reads in that order too.
void GridColumns::move(std::size_t column, std::size_t place) {
    std::vector<std::size_t> shown = order;
    shown.erase(shown.begin() + static_cast<std::ptrdiff_t>(getPlace(column)));
    const bool pinned = columns[column].pinned;
    const std::size_t at = std::clamp(place, pinned ? 0 : pinnedCount, pinned ? pinnedCount - 1 : columns.size() - 1);
    shown.insert(shown.begin() + static_cast<std::ptrdiff_t>(at), column);

    std::vector<Column> moved;
    moved.reserve(columns.size());
    for (const std::size_t index : shown) {
        moved.push_back(std::move(columns[index]));
    }

    columns = std::move(moved);
    arrange();
}

std::size_t GridColumns::getPlace(std::size_t column) const noexcept {
    return static_cast<std::size_t>(std::ranges::find(order, column) - order.begin());
}

void GridColumns::arrange() {
    order.clear();
    pinnedCount = 0;
    pinnedWidth = 0.0F;
    bodyMinimum = 0.0F;
    sharedMinimums.clear();
    for (std::size_t column = 0; column < columns.size(); ++column) {
        if (columns[column].pinned) {
            order.push_back(column);
            pinnedWidth += *getFixedWidth(columns[column]);
            ++pinnedCount;
        }
    }

    for (std::size_t column = 0; column < columns.size(); ++column) {
        const Column& entry = columns[column];
        if (entry.pinned) {
            continue;
        }

        order.push_back(column);
        bodyMinimum += getFixedWidth(entry).value_or(getMinimumWidth(entry));
        if (!entry.width) {
            sharedMinimums.push_back(getMinimumWidth(entry));
        }
    }
}

// The cells pad their text by the spaces of the theme that the header pads its titles by, so a title stands over the values of its column. The pinned cells come first, and the body holds the others in the part that scrolls, at least as wide as their least widths.
core::Json GridColumns::buildTypes(bool indented) const {
    core::Json pinned = core::Json::array();
    core::Json scrolled = core::Json::array();
    for (const std::size_t column : order) {
        const bool first = column == order.front();
        core::Json cell = buildCell(columns[column], indented && first);
        (columns[column].pinned ? pinned : scrolled).push_back(std::move(cell));
    }

    core::Json moving{{"kind", "haylen.row"}, {"part", kScrolledPart}, {"gap", 0}, {"width", 0}, {"grow", 1}, {"minWidth", bodyMinimum}, {"children", std::move(scrolled)}};
    core::Json body{{"kind", "haylen.row"}, {"part", kBodyPart}, {"gap", 0}, {"width", 0}, {"grow", 1}, {"style", {{"clip", "bounds"}}}, {"children", core::Json::array({std::move(moving)})}};
    pinned.push_back(std::move(body));
    core::Json row{{"kind", "haylen.row"}, {"gap", 0}, {"children", std::move(pinned)}};
    return core::Json{{"row", {{"template", std::move(row)}, {"interactive", true}}}};
}

// A column with a width keeps it, and the others grow from nothing to equal shares of the rest, held back by their minimum widths. A check column holds no text, since the grid paints its mark. The first cell of an indented row holds the room of the depth of its item before its label.
core::Json GridColumns::buildCell(const Column& column, bool indented) const {
    core::Json cell;
    if (column.type == Type::Check) {
        cell = core::Json{{"kind", "haylen.spacer"}, {"part", column.key}};
    } else {
        cell = core::Json{{"kind", "haylen.label"}, {"part", column.key}, {"bind", {{"text", column.key}}}, {"wrap", false}, {"textAlign", PropertyWriter::toChoice(column.align)}, {"style", {{"padding", {"space.small", "space.medium"}}}}};
    }

    if (indented) {
        cell["grow"] = 1;
        cell["width"] = 0;
        core::Json indent{{"kind", "haylen.spacer"}, {"width", 0}, {"bind", {{"width", kIndentField}}}};
        cell = core::Json{{"kind", "haylen.row"}, {"gap", 0}, {"children", {std::move(indent), std::move(cell)}}};
    }

    if (const std::optional<float> width = getFixedWidth(column)) {
        cell["width"] = *width;
    } else {
        cell["width"] = 0;
        cell["grow"] = 1;
        cell["minWidth"] = getMinimumWidth(column);
    }

    return cell;
}

float GridColumns::getTitleHeight(Context& context) {
    return context.getMetric(Theme::Metric::ListRowHeight) * 0.75F;
}

float GridColumns::getFilterHeight(Context& context) {
    return context.getMetric(Theme::Metric::ControlHeight) + context.getLength(Theme::Length::SpaceSmall);
}

float GridColumns::getHeaderHeight(Context& context) const {
    return getTitleHeight(context) + (hasFilters() ? getFilterHeight(context) : 0.0F);
}

float GridColumns::getScrollRange(float width) const noexcept {
    return std::max(0.0F, bodyMinimum - std::max(0.0F, width - pinnedWidth));
}

// The shared columns split what the fixed columns leave of the part that scrolls as the layout of a row splits it. Returns the share of each column that its minimum does not hold.
float GridColumns::getSharedExtra(float width) const noexcept {
    const float fixed = bodyMinimum - std::accumulate(sharedMinimums.begin(), sharedMinimums.end(), 0.0F);
    return shareRoom(std::max(width - pinnedWidth, bodyMinimum) - fixed, sharedMinimums);
}

// Columns whose minimum is above the share keep it, which leaves less for the others, until every other share stands above its minimum.
float GridColumns::shareRoom(float room, std::span<const float> minimums) noexcept {
    std::size_t growing = minimums.size();
    float share = growing == 0 ? 0.0F : std::max(0.0F, room) / static_cast<float>(growing);
    for (bool bounded = true; bounded && growing > 0;) {
        float left = room;
        std::size_t open = 0;
        for (const float minimum : minimums) {
            if (minimum > share) {
                left -= minimum;
            } else {
                ++open;
            }
        }

        const float next = open == 0 ? share : std::max(0.0F, left) / static_cast<float>(open);
        bounded = open != growing && next != share;
        growing = open;
        share = next;
    }

    return share;
}

float GridColumns::getWidth(const Column& column, float share) const noexcept {
    const std::optional<float> width = getFixedWidth(column);
    return width ? *width : std::max(getMinimumWidth(column), share);
}

// The grown widths are whole units, so the cells and the titles of a column share their edges.
std::optional<float> GridColumns::getFixedWidth(const Column& column) const noexcept {
    if (!column.width) {
        return std::nullopt;
    }

    return growth == 1.0F ? *column.width : std::round(*column.width * growth);
}

float GridColumns::getMinimumWidth(const Column& column) const noexcept {
    const float minimum = growth == 1.0F ? column.minWidth : std::round(column.minWidth * growth);
    return std::max(minimum, column.titleWidth);
}

float GridColumns::getArrowWidth(Context& context) {
    return context.getMetric(Theme::Metric::IconSize) * kArrowShare * 2.0F;
}

float GridColumns::getArrowGap(Context& context) {
    return context.getLength(Theme::Length::SpaceSmall) * 0.5F;
}

bool GridColumns::followText(Context& context) {
    const float padding = context.getLength(Theme::Length::SpaceMedium);
    const float arrow = getArrowGap(context) + getArrowWidth(context);
    const float grown = context.getWidthGrowth();
    bool changed = std::exchange(growth, grown) != grown;
    for (Column& column : columns) {
        const float title = Typography::measure(context, Theme::Font::Caption, context.getText(column.text)).x;
        const float least = title > 0.0F ? title + padding + std::max(padding, column.sortable ? arrow : 0.0F) : 0.0F;
        changed = std::exchange(column.titleWidth, least) != least || changed;
    }

    if (changed) {
        arrange();
    }

    return changed;
}

math::Rect2D GridColumns::getColumn(Context& context, std::size_t column, const math::Rect2D& area, float scroll) const {
    const float share = getSharedExtra(area.width);
    float x = area.x;
    for (const std::size_t before : order) {
        if (before == column) {
            break;
        }

        x += getWidth(columns[before], share);
    }

    if (!columns[column].pinned) {
        x -= scroll;
    }

    return context.mirror({x, area.y, getWidth(columns[column], share), area.height}, area);
}

math::Rect2D GridColumns::getBody(Context& context, const math::Rect2D& area) const {
    const float pinned = std::min(pinnedWidth, area.width);
    return context.mirror({area.x + pinned, area.y, area.width - pinned, area.height}, area);
}

std::optional<std::size_t> GridColumns::findAt(Context& context, const math::Rect2D& area, float scroll, math::Vec2 point) const {
    const math::Rect2D body = getBody(context, area);
    for (const std::size_t column : order) {
        const math::Rect2D placed = getColumn(context, column, area, scroll);
        const bool shown = columns[column].pinned || (point.x >= body.x && point.x < body.getRight());
        if (shown && point.x >= placed.x && point.x < placed.getRight()) {
            return column;
        }
    }

    return std::nullopt;
}

// A title shares the edge of the cells of its column. The arrow of the sorted column stands beside its title on the side away from that edge, in the free room of the column and its padding there, and only a column too narrow for both shortens the title. The titles of the body fade at the edges of the body that they continue past, and at its start only where no pinned column covers what scrolls under it, as the rows do.
void GridColumns::paintTitles(Painter& painter, Context& context, const math::Rect2D& titles, const SidewaysScroll& scroll, std::optional<std::size_t> sorted, bool descending) const {
    const float padding = context.getLength(Theme::Length::SpaceMedium);
    const float arrowWidth = getArrowWidth(context);
    const float arrowGap = getArrowGap(context);
    const math::Color muted = context.getColor(Theme::Color::TextMuted);
    const math::Rect2D body = getBody(context, titles);
    const auto offset = static_cast<float>(scroll.getOffset());
    const std::optional<graphics2d::Renderer2D::Fade> fade = scroll.getFade(context, body, pinnedWidth > 0.0F);
    // clang-format off
    const auto paintTitle = [&](std::size_t column) {
        const math::Rect2D cell = getColumn(context, column, titles, offset);
        const std::string_view title = context.getText(columns[column].text);
        const Alignment align = columns[column].align;
        if (sorted != column) {
            Typography::drawAligned(painter, context, Theme::Font::Caption, cell.inset({padding, 0.0F, padding, 0.0F}), muted, title, align);
            return;
        }

        // A centered title keeps the room of the arrow on both sides, so it stays in the middle.
        const float beside = arrowWidth + arrowGap;
        const float before = align == Alignment::Start ? padding : beside;
        const float after = align == Alignment::End ? padding : beside;
        const float room = std::max(0.0F, cell.width - before - after);
        const float shown = std::min(Typography::measure(context, Theme::Font::Caption, title).x, room);
        const math::Rect2D text = context.mirror({cell.x + before, cell.y, room, cell.height}, cell);
        Typography::drawAligned(painter, context, Theme::Font::Caption, text, muted, title, align);

        const float edge = align == Alignment::Center ? cell.x + before + (room + shown) * 0.5F : cell.x + before + shown;
        const float left = align == Alignment::End ? cell.getRight() - padding - shown - beside : edge + arrowGap;
        const math::Rect2D arrow = context.mirror({left, cell.y, arrowWidth, cell.height}, cell);
        Widgets::arrow(painter, context, arrow.getCenter(), arrowWidth * 0.5F, descending ? FocusDirection::Down : FocusDirection::Up, context.getColor(Theme::Color::Text));
    };
    // clang-format on

    for (const std::size_t column : order) {
        if (columns[column].pinned) {
            paintTitle(column);
        }
    }

    painter.pushClip(body);
    if (fade) {
        painter.pushFade(body, *fade);
    }

    for (const std::size_t column : order) {
        if (!columns[column].pinned) {
            paintTitle(column);
        }
    }

    if (fade) {
        painter.popFade();
    }

    painter.popClip();

    const float border = context.getMetric(Theme::Metric::BorderWidth);
    Widgets::line(painter, {titles.x, titles.getBottom() - border}, {titles.getRight(), titles.getBottom() - border}, border, context.getColor(Theme::Color::Border));
    if (pinnedWidth > 0.0F && pinnedWidth < titles.width) {
        const float edge = context.isRightToLeft() ? body.getRight() : body.x;
        Widgets::line(painter, {edge, titles.y}, {edge, titles.getBottom()}, border, context.getColor(Theme::Color::Border));
    }
}

void GridColumns::paintTitleHighlight(Painter& painter, Context& context, const math::Rect2D& titles, float scroll, const std::vector<InteractionState>& states) const {
    const math::Rect2D body = getBody(context, titles);
    for (std::size_t column = 0; column < columns.size() && column < states.size(); ++column) {
        const math::Rect2D cell = getColumn(context, column, titles, scroll);
        const math::Rect2D shown = columns[column].pinned ? cell : cell.intersection(body);
        if (!shown.isEmpty()) {
            ListRow::paintHighlight(painter, context, shown, states[column], false, ListRow::getRadii(context, shown));
        }
    }
}

} // namespace haylen::ui
