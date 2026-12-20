#include "ui/components/collections/TreeTable.hpp"

#include <algorithm>
#include <string>
#include <utility>

#include <imgui.h>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

TreeTable::TreeTable() : GridCollection(false, true), shownItems(std::make_shared<CollectionItems>()) {}

void TreeTable::describe(KindBuilder<TreeTable>& builder) {
    const Invalidation shown = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("TreeTable").parts({"header", "cell", "scrollbar"});
    describeBehavior(builder);
    describeColumns(builder);
    builder.event<Toggled>();
    builder.custom<&TreeTable::readItems, &TreeTable::writeItems>("items", {.invalidation = shown});
    builder.custom<&TreeTable::readExpanded, &TreeTable::writeExpanded>("expanded", {.invalidation = shown, .player = true});
}

void TreeTable::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list of items");
    }

    std::vector<Item> parsed;
    std::set<std::string, std::less<>> ids;
    for (const core::Json& entry : *value) {
        parsed.push_back(readItem(reader, name, entry, 0, ids));
    }

    items = std::move(parsed);
    rowsDirty = true;
}

// Every field of an item besides its id and its children is a value that a column may show, and the fields that start with `#` belong to the engine.
TreeTable::Item TreeTable::readItem(const PropertyReader& reader, std::string_view name, const core::Json& value, std::size_t depth, std::set<std::string, std::less<>>& ids) {
    if (depth >= kMaxDepth) {
        reader.fail(name, "nests items deeper than " + std::to_string(kMaxDepth) + " levels");
    }

    if (!value.is_object() || !value.contains("id") || !value.at("id").is_string() || value.at("id").get_ref<const std::string&>().empty()) {
        reader.fail(name, "must hold objects with a non-empty string id");
    }

    Item item{.id = value.at("id").get<std::string>(), .values = core::Json::object(), .children = {}};
    if (!ids.insert(item.id).second) {
        reader.fail(name, "uses the item id \"" + item.id + "\" more than once");
    }

    for (const auto& [key, field] : value.items()) {
        if (key == "id") {
            continue;
        }

        if (key == "children") {
            if (!PropertyReader::isList(field)) {
                reader.fail(name, "gives the item \"" + item.id + "\" children that are not a list of items");
            }

            for (const core::Json& child : field) {
                item.children.push_back(readItem(reader, name, child, depth + 1, ids));
            }

            continue;
        }

        if (key.starts_with('#')) {
            reader.fail(name, "gives the item \"" + item.id + "\" the field \"" + key + "\", but fields that start with \"#\" belong to the engine");
        }

        item.values[key] = field;
    }

    return item;
}

core::Json TreeTable::writeItems(std::string_view) const {
    return writeBranch(items);
}

core::Json TreeTable::writeBranch(const std::vector<Item>& branch) {
    core::Json list = core::Json::array();
    for (const Item& item : branch) {
        core::Json entry = item.values;
        entry["id"] = item.id;
        if (!item.children.empty()) {
            entry["children"] = writeBranch(item.children);
        }

        list.push_back(std::move(entry));
    }

    return list;
}

void TreeTable::readExpanded(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    expandedGiven = true;
    if (!PropertyReader::isList(*listed) || !std::ranges::all_of(*listed, &core::Json::is_string)) {
        reader.fail(name, "must be a list of item ids");
    }

    expanded.clear();
    for (const core::Json& entry : *listed) {
        expanded.insert(entry.get<std::string>());
    }

    rowsDirty = true;
}

core::Json TreeTable::writeExpanded(std::string_view) const {
    core::Json ids = core::Json::array();
    for (const std::string& item : expanded) {
        ids.push_back(item);
    }

    return ids;
}

// The open items of the node that this one replaced stay open unless the app named the open items of this one.
void TreeTable::restoreKeptState(const NodeStateStore::State& state) {
    if (state.expanded && !expandedGiven) {
        expanded = *state.expanded;
        rowsDirty = true;
    }
}

// The rows follow the items before the collection binds its cells, with the room of a level that the theme of the node gave the last time it drew.
void TreeTable::prepare(Context& context) {
    if (indent == 0.0F) {
        indent = context.getMetric(Theme::Metric::IconSize);
    }

    refreshRows();
    GridCollection::prepare(context);
}

// Right opens and left closes the focused row, from the side the UI starts, and a press on an arrow opens or closes its row once the rows drew, so the rows change only between frames.
void TreeTable::render(Context& context, const math::Rect& bounds) {
    const std::optional<FocusDirection> direction = takeFocusDirection(context);
    const float level = context.getMetric(Theme::Metric::IconSize);
    if (level != indent) {
        indent = level;
        rowsDirty = true;
    }

    GridCollection::render(context, bounds);

    const std::optional<std::size_t> focused = getFocusedIndex();
    if (direction && focused && *focused < rows.size() && rows[*focused].parent && rows[*focused].open == (Widgets::getStep(context, *direction) < 0)) {
        pendingToggle = std::string(getSource()->getId(*focused));
    }

    if (pendingToggle) {
        toggle(context, *std::exchange(pendingToggle, std::nullopt));
    }

    if (refreshRows()) {
        context.requestFrame();
    }
}

bool TreeTable::refreshRows() {
    if (!rowsDirty) {
        return false;
    }

    rowsDirty = false;
    rows.clear();
    std::vector<CollectionItems::Item> listed;
    addRows(items, 0, listed);
    shownItems->assign(std::move(listed));
    if (getSource() != shownItems) {
        showItems(shownItems);
    }

    return true;
}

void TreeTable::addRows(const std::vector<Item>& branch, std::uint16_t depth, std::vector<CollectionItems::Item>& listed) {
    for (const Item& item : branch) {
        const bool parent = !item.children.empty();
        const bool open = parent && expanded.contains(item.id);
        core::Json fields = item.values;
        fields[std::string(GridColumns::kIndentField)] = indent * static_cast<float>(depth + 1);
        listed.push_back({.id = item.id, .type = {}, .fields = std::move(fields)});
        rows.push_back({.depth = depth, .parent = parent, .open = open});

        if (open) {
            addRows(item.children, static_cast<std::uint16_t>(depth + 1), listed);
        }
    }
}

// The arrow of a row lies in the last level of the room before its first column.
math::Rect TreeTable::getArrow(Context& context, const math::Rect& rect, std::uint16_t depth) const {
    return context.mirror({rect.x + indent * static_cast<float>(depth), rect.y, indent, rect.height}, rect);
}

// A screen reader reads the row of an open item as expanded.
std::uint8_t TreeTable::describeCellAccessibility(const CollectionCell& cell) const {
    const std::size_t index = cell.getIndex();
    const bool open = index < rows.size() && rows[index].parent && rows[index].open;
    return open ? platform::AccessibilityElement::Expanded : 0;
}

bool TreeTable::takePress(Context& context, std::size_t index, const math::Rect& rect, std::optional<math::Vec2> point) {
    if (!point || index >= rows.size() || !rows[index].parent || !getArrow(context, rect, rows[index].depth).contains(*point)) {
        return false;
    }

    pendingToggle = std::string(getSource()->getId(index));
    return true;
}

void TreeTable::paintCell(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect& rect) {
    const std::size_t index = cell.getIndex();
    if (index >= rows.size() || !rows[index].parent) {
        return;
    }

    const Row& row = rows[index];
    const math::Rect arrow = getArrow(context, rect, row.depth);
    Widgets::arrow(painter, context, arrow.getCenter(), indent * 0.4F, Widgets::mirror(context, row.open ? ImGuiDir_Down : ImGuiDir_Right), context.getColor(Theme::Color::TextMuted));
}

void TreeTable::toggle(Context& context, const std::string& item) {
    const bool open = !expanded.contains(item);
    if (open) {
        expanded.insert(item);
    } else {
        expanded.erase(item);
    }

    rowsDirty = true;
    context.playSound(Theme::Sound::Press);
    context.emit(*this, Toggled{.item = item, .expanded = open});
}

} // namespace haylen::ui
