#include "debug/InspectorWindow.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <exception>
#include <format>
#include <iterator>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include <fast_float/fast_float.h>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "ui/components/choices/Toggle.hpp"
#include "ui/components/collections/TreeTable.hpp"
#include "ui/components/tools/Inspector.hpp"

namespace haylen::debug {

bool InspectorWindow::isShown() const {
    return debug.isInspectorVisible();
}

void InspectorWindow::close() {
    debug.setInspectorVisible(false);
}

// A body that shows again starts from the first refresh, with the root of the scenes open and no edit. The table and the editor keep their places from the start, so a selection shows its fields on a screen of any height and moves no row.
core::Json InspectorWindow::buildBody() {
    branches.clear();
    rows.clear();
    expanded = {std::string(kOpenRoot)};
    selected.clear();
    inspector.highlight({});
    fieldsBranch.clear();
    fieldKeys.clear();
    shownFields = core::Json::array();
    status.clear();
    failed = false;
    statusChanged = false;
    shownPicking = debug.isPicking();
    elapsed = 0.0;
    refreshed = -1.0;

    // clang-format off
    const core::Json columns = core::Json::array({{{"key", "name"}, {"text", "Name"}}, {{"key", "value"}, {"text", "Value"}}});
    return core::Json::array({
        {{"kind", "haylen.label"}, {"id", "status"}, {"text", kHint}, {"color", "textMuted"}},
        {{"kind", "haylen.toggle"}, {"id", "pick"}, {"text", kPickLabel}, {"checked", shownPicking}, {"visible", picks}},
        {{"kind", "haylen.treeTable"}, {"id", "values"}, {"height", kTableHeight}, {"grow", kTableHeight / kFieldsHeight}, {"selection", "single"}, {"expanded", core::Json::array({kOpenRoot})}, {"columns", columns}, {"items", core::Json::array()}},
        {{"kind", "haylen.label"}, {"id", "editing"}, {"text", kEditorHint}},
        {{"kind", "haylen.inspector"}, {"id", "fields"}, {"height", kFieldsHeight}, {"grow", 1}},
    });
    // clang-format on
}

// The rows refresh by the real time of the frames that show the window, and at once after an edit or a row that opened or closed.
void InspectorWindow::update(ui::Gui& gui, double seconds) {
    elapsed += seconds;
    if (refreshed >= 0.0 && elapsed - refreshed < kRefreshSeconds) {
        return;
    }

    refresh(gui);
}

// The branches list into the storage they keep, and the table takes new rows only when a branch changed, opened or closed.
void InspectorWindow::refresh(ui::Gui& gui) {
    refreshed = elapsed;
    for (auto& [id, branch] : branches) {
        branch.visited = false;
    }

    bool changed = listBranch(0, std::string());
    changed = std::erase_if(branches, [](const auto& entry) { return !entry.second.visited; }) > 0 || changed;
    if (changed) {
        rows.clear();
        core::Json items = core::Json::array();
        writeItems(std::string(), 0, items);
        gui.set("values", {{"items", std::move(items)}});
        showEditor(gui);
    }

    if (std::exchange(statusChanged, false)) {
        gui.set("status", {{"text", status.empty() ? kHint : std::string_view(status)}, {"color", failed ? "dangerText" : "textMuted"}});
    }

    if (debug.isPicking() != shownPicking) {
        shownPicking = debug.isPicking();
        gui.set("pick", {{"checked", shownPicking}});
    }
}

bool InspectorWindow::isSame(const std::vector<Inspector::Entry>& first, const std::vector<Inspector::Entry>& second) noexcept {
    // clang-format off
    return std::ranges::equal(first, second, [](const Inspector::Entry& left, const Inspector::Entry& right) {
        return left.key == right.key && left.type == right.type && left.value == right.value && left.editable == right.editable && left.expandable == right.expandable;
    });
    // clang-format on
}

// Keys may hold dots, and the values of one table may share the text of their keys, such as the keys `1` and `"1"` or several tables, so a backslash marks the dots of a key and the number of a key that came before.
void InspectorWindow::appendId(std::string& id, std::span<const Inspector::Entry> entries, std::size_t index) {
    if (!id.empty()) {
        id += '.';
    }

    const std::string& key = entries[index].key;
    for (const char character : key) {
        if (character == '.' || character == '\\') {
            id += '\\';
        }

        id += character;
    }

    if (const auto before = std::ranges::count(entries.first(index), key, &Inspector::Entry::key); before > 0) {
        std::format_to(std::back_inserter(id), "\\{}", before);
    }
}

// The map keeps every branch where it is while the branches of the open rows below it join.
bool InspectorWindow::listBranch(std::size_t depth, const std::string& id) {
    auto found = branches.find(id);
    bool changed = found == branches.end();
    if (changed) {
        found = branches.emplace(id, Branch{}).first;
    }

    Branch& branch = found->second;
    branch.visited = true;
    try {
        inspector.list(std::span<const std::string>(path.data(), depth), branch.listing);
        branch.error.clear();
    } catch (const std::exception& error) {
        branch.listing.entries.clear();
        branch.error = core::ExceptionText::describe(error);
    }

    const std::vector<Inspector::Entry>& entries = branch.listing.entries;
    changed = changed || branch.error != branch.shownError || !isSame(entries, branch.shown);
    branch.ids.resize(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        branch.ids[index].assign(id);
        appendId(branch.ids[index], entries, index);
    }

    if (path.size() == depth) {
        path.emplace_back();
    }

    for (std::size_t index = 0; index < entries.size(); ++index) {
        if (entries[index].expandable && expanded.contains(branch.ids[index])) {
            path[depth].assign(entries[index].key);
            changed = listBranch(depth + 1, branch.ids[index]) || changed;
        }
    }

    return changed;
}

// A value that holds others opens into the values it holds once its row is open, and every other value shows what it holds, or its type when it tells nothing more, such as an object of a bound type.
void InspectorWindow::writeItems(const std::string& id, std::size_t depth, core::Json& items) {
    Branch& branch = branches.at(id);
    branch.shown = branch.listing.entries;
    branch.shownError = branch.error;
    if (!branch.error.empty()) {
        items.push_back({{"id", "error:" + id}, {"name", branch.error}, {"value", ""}});
        return;
    }

    const std::vector<Inspector::Entry>& entries = branch.listing.entries;
    if (entries.empty()) {
        items.push_back({{"id", "empty:" + id}, {"name", "Empty"}, {"value", ""}});
        return;
    }

    path.resize(std::max(path.size(), depth + 1));
    for (std::size_t index = 0; index < entries.size(); ++index) {
        const Inspector::Entry& entry = entries[index];
        const std::string& entryId = branch.ids[index];
        path[depth].assign(entry.key);
        core::Json item{{"id", entryId}, {"name", entry.key}, {"value", entry.value.empty() ? entry.type : entry.value}};
        if (entry.expandable && branches.contains(entryId)) {
            core::Json children = core::Json::array();
            writeItems(entryId, depth + 1, children);
            item["children"] = std::move(children);
        } else if (entry.expandable) {
            item["hasChildren"] = true;
        }

        items.push_back(std::move(item));
        rows.insert_or_assign(entryId, Row{.path = std::vector<std::string>(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(depth + 1)), .branch = id, .entry = entry});
    }
}

// The editor shows the fields of the value of the selected row once the row is open, and otherwise those of the value that holds the selected row, with the values that hold others left out. The properties of the editor change only when the fields do, so its edits keep their undo while the values refresh.
void InspectorWindow::showEditor(ui::Gui& gui) {
    const auto found = rows.find(selected);
    fieldsBranch.clear();
    fieldKeys.clear();
    std::span<const std::string> holder;
    if (found != rows.end()) {
        const bool open = found->second.entry.expandable && branches.contains(selected);
        fieldsBranch = open ? selected : found->second.branch;
        holder = std::span<const std::string>(found->second.path).first(found->second.path.size() - (open ? 0 : 1));
    }

    core::Json fields = core::Json::array();
    core::Json values = core::Json::object();
    const auto branch = found != rows.end() ? branches.find(fieldsBranch) : branches.end();
    if (branch != branches.end()) {
        for (const Inspector::Entry* entry : listFields(branch->second.listing.entries)) {
            const std::string_view type = getFieldType(*entry);
            const std::string name = std::to_string(fieldKeys.size());
            fields.push_back(describeField(*entry, name, type));
            if (std::optional<core::Json> value = readField(*entry, type)) {
                values[name] = std::move(*value);
            }
            fieldKeys.push_back(entry->key);
        }
    }

    gui.set("editing", {{"text", fieldKeys.empty() ? std::string(kEditorHint) : std::format("Fields of \"{}\"", Inspector::joinPath(holder))}});
    if (fields != shownFields) {
        gui.set("fields", {{"properties", fields}, {"values", std::move(values)}});
        shownFields = std::move(fields);
        return;
    }

    gui.set("fields", {{"values", std::move(values)}});
}

// The fields without a group come first, and then the fields of each group in the order that the first field of the group comes in, so the fields of a group follow each other under its title.
std::vector<const Inspector::Entry*> InspectorWindow::listFields(const std::vector<Inspector::Entry>& entries) {
    std::vector<std::string_view> groups{std::string_view()};
    for (const Inspector::Entry& entry : entries) {
        const std::string_view group = entry.metadata.group;
        if (!getFieldType(entry).empty() && std::ranges::find(groups, group) == groups.end()) {
            groups.push_back(group);
        }
    }

    std::vector<const Inspector::Entry*> fields;
    for (const std::string_view group : groups) {
        for (const Inspector::Entry& entry : entries) {
            if (!getFieldType(entry).empty() && entry.metadata.group == group) {
                fields.push_back(&entry);
            }
        }
    }

    return fields;
}

// A field shows the group, the hint, the range and the unit that the type of its value gives it, and an enum offers the names of its values.
core::Json InspectorWindow::describeField(const Inspector::Entry& entry, const std::string& name, std::string_view type) {
    core::Json field{{"name", name}, {"type", type}, {"label", entry.key}, {"readOnly", !entry.editable}};
    const Inspector::Metadata& metadata = entry.metadata;
    if (!metadata.group.empty()) {
        field["group"] = metadata.group;
    }

    if (!metadata.hint.empty()) {
        field["hint"] = metadata.hint;
    }

    if (metadata.range) {
        field["min"] = metadata.range->min;
        field["max"] = metadata.range->max;
        field["step"] = metadata.range->step;
    }

    if (!metadata.unit.empty()) {
        field["unit"] = metadata.unit;
    }

    if (type == ui::PropertyEditors::kChoice) {
        field["choices"] = metadata.options;
    }

    return field;
}

std::string_view InspectorWindow::getFieldType(const Inspector::Entry& entry) noexcept {
    if (entry.type == "boolean") {
        return "boolean";
    }

    if (entry.type == "number" || entry.type == "integer") {
        return "number";
    }

    if (entry.type == "string") {
        return "string";
    }

    if (entry.type == "enum" && !entry.metadata.options.empty()) {
        return ui::PropertyEditors::kChoice;
    }

    return entry.type == kColorType || getAxisCount(entry.type) > 0 ? std::string_view(entry.type) : std::string_view();
}

std::size_t InspectorWindow::getAxisCount(std::string_view type) noexcept {
    if (type == "vec2") {
        return 2;
    }

    if (type == "vec3") {
        return 3;
    }

    return type == "vec4" || type == "quat" ? 4 : 0;
}

// A number that does not read back as a finite number, such as one too large to write in full, leaves its editor empty, as a vector or a color with such a number does.
std::optional<core::Json> InspectorWindow::readField(const Inspector::Entry& entry, std::string_view type) {
    if (type == "boolean") {
        return core::Json(entry.value == "true");
    }

    if (type == "string" || type == ui::PropertyEditors::kChoice) {
        return core::Json(entry.value);
    }

    std::array<float, 4> parts{};
    if (type == kColorType) {
        return Inspector::readNumbers(entry.value, parts) ? std::optional(core::Json(math::Color{parts[0], parts[1], parts[2], parts[3]}.toHex())) : std::nullopt;
    }

    if (const std::size_t axes = getAxisCount(type); axes > 0) {
        const std::span<float> numbers = std::span(parts).first(axes);
        return Inspector::readNumbers(entry.value, numbers) ? std::optional(core::Json(numbers)) : std::nullopt;
    }

    double number = 0.0;
    const char* end = entry.value.data() + entry.value.size();
    const auto [stop, error] = fast_float::from_chars(entry.value.data(), end, number);
    if (error != std::errc{} || stop != end || !std::isfinite(number)) {
        return std::nullopt;
    }

    return core::Json(number);
}

void InspectorWindow::hear(ui::Gui& gui, const ui::NodeEvent& event) {
    const std::string& id = event.getId();
    if (const auto* toggled = event.as<ui::TreeTable::Toggled>(); toggled != nullptr && id == "values") {
        if (toggled->expanded) {
            expanded.insert(toggled->item);
        } else {
            expanded.erase(toggled->item);
        }

        refreshed = -1.0;
        return;
    }

    if (const auto* chosen = event.as<ui::Collection::Selected>(); chosen != nullptr && id == "values") {
        selected = chosen->selected.value_or(true) ? chosen->item : std::string();
        const auto row = rows.find(selected);
        inspector.highlight(row != rows.end() ? std::span<const std::string>(row->second.path) : std::span<const std::string>());
        showEditor(gui);
        return;
    }

    if (const auto* changed = event.as<ui::Toggle::Changed>(); changed != nullptr && id == "pick") {
        debug.setPicking(changed->checked);
        return;
    }

    if (const auto* edited = event.as<ui::Inspector::Edited>(); edited != nullptr && id == "fields") {
        applyField(gui, edited->property);
    }
}

// An edit, an undo and a redo of a field all set the value that the editor holds now, written as the text that the inspector reads.
void InspectorWindow::applyField(ui::Gui& gui, const std::string& property) {
    std::size_t index = 0;
    const std::from_chars_result read = std::from_chars(property.data(), property.data() + property.size(), index);
    const std::optional<core::Json> fields = gui.getProperties("fields");
    if (read.ec != std::errc{} || index >= fieldKeys.size() || !fields) {
        return;
    }

    const core::Json& values = fields->at("values");
    const auto value = values.find(property);
    if (value == values.end()) {
        return;
    }

    std::vector<std::string> edited;
    if (const auto holder = rows.find(fieldsBranch); holder != rows.end()) {
        edited = holder->second.path;
    }
    edited.push_back(fieldKeys[index]);

    if (value->is_boolean()) {
        apply(edited, value->get<bool>() ? "true" : "false");
    } else if (value->is_number()) {
        apply(edited, std::format("{}", value->get<double>()));
    } else if (value->is_string()) {
        apply(edited, value->get<std::string>());
    } else if (value->is_array()) {
        std::string text;
        Inspector::appendTuple(text, value->get<std::vector<float>>());
        apply(edited, text);
    }
}

void InspectorWindow::apply(std::span<const std::string> edited, std::string_view text) {
    try {
        inspector.set(edited, text);
        tell(std::format("Set \"{}\" to {}.", Inspector::joinPath(edited), text));
    } catch (const std::exception& error) {
        tell(core::ExceptionText::describe(error));
        failed = true;
    }
}

void InspectorWindow::move(Picking& picking, const math::Mat4& transform) {
    try {
        picking.move(transform);
        const math::Vec4 position = transform.getColumn(3);
        tell(std::format("The selection stands at {}, {}, {}.", position.x, position.y, position.z));
    } catch (const std::exception& error) {
        tell(core::ExceptionText::describe(error));
        failed = true;
    }
}

void InspectorWindow::tell(std::string_view text) {
    status = text;
    failed = false;
    statusChanged = true;
    refreshed = -1.0;
}

} // namespace haylen::debug
