#include "debug/InspectorWindow.hpp"

#include <algorithm>
#include <cstddef>
#include <exception>
#include <format>
#include <utility>

#include "haylen/debug/DebugPlugin.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "ui/components/choices/Toggle.hpp"
#include "ui/components/collections/TreeTable.hpp"
#include "ui/components/inputs/TextEntry.hpp"

namespace haylen::debug {

bool InspectorWindow::isShown() const {
    return debug.isInspectorVisible();
}

void InspectorWindow::close() {
    debug.setInspectorVisible(false);
}

// A body that shows again starts from the first refresh, with the root of the scenes open and no edit.
core::Json InspectorWindow::buildBody() {
    branches.clear();
    rows.clear();
    expanded = {std::string(kOpenRoot)};
    selected.clear();
    editedRow.clear();
    status.clear();
    failed = false;
    statusChanged = false;
    shownPicking = debug.isPicking();
    elapsed = 0.0;
    refreshed = -1.0;

    // clang-format off
    const core::Json columns = core::Json::array({{{"key", "name"}, {"text", "Name"}}, {{"key", "value"}, {"text", "Value"}}});
    return core::Json::array({
        {{"kind", "label"}, {"id", "status"}, {"text", kHint}, {"color", "textMuted"}},
        {{"kind", "toggle"}, {"id", "pick"}, {"text", kPickLabel}, {"checked", shownPicking}, {"visible", picks}},
        {{"kind", "treeTable"}, {"id", "values"}, {"height", kTableHeight}, {"selection", "single"}, {"expanded", core::Json::array({kOpenRoot})}, {"columns", columns}, {"items", core::Json::array()}},
        {{"kind", "label"}, {"id", "editing"}, {"text", ""}, {"visible", false}},
        {{"kind", "textField"}, {"id", "editText"}, {"visible", false}},
        {{"kind", "toggle"}, {"id", "editCheck"}, {"visible", false}},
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
        provider.list(std::span<const std::string>(path.data(), depth), branch.listing);
        branch.error.clear();
    } catch (const std::exception& error) {
        branch.listing.entries.clear();
        branch.error = error.what();
    }

    const std::vector<Inspector::Entry>& entries = branch.listing.entries;
    changed = changed || branch.error != branch.shownError || !isSame(entries, branch.shown);
    branch.ids.resize(entries.size());
    for (std::size_t index = 0; index < entries.size(); ++index) {
        branch.ids[index].assign(id);
        Inspector::appendKey(branch.ids[index], entries[index].key);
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
        rows.insert_or_assign(entryId, Row{.path = std::vector<std::string>(path.begin(), path.begin() + static_cast<std::ptrdiff_t>(depth + 1)), .entry = entry});
    }
}

// The editor shows the value of the selected row while it can change, a switch for a boolean and a field for any other value, which keeps what the person types until another row is selected.
void InspectorWindow::showEditor(ui::Gui& gui) {
    const auto found = rows.find(selected);
    const Row* row = found != rows.end() && found->second.entry.editable ? &found->second : nullptr;
    const bool boolean = row != nullptr && row->entry.type == "boolean";
    gui.set("editing", {{"visible", row != nullptr}, {"text", row != nullptr ? std::format("Value of \"{}\"", Inspector::joinPath(row->path)) : std::string()}});
    gui.set("editCheck", {{"visible", boolean}, {"checked", boolean && row->entry.value == "true"}});
    gui.set("editText", {{"visible", row != nullptr && !boolean}});
    if (row != nullptr && !boolean && editedRow != selected) {
        gui.set("editText", {{"value", row->entry.value}});
    }

    editedRow = row != nullptr ? selected : std::string();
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
        showEditor(gui);
        return;
    }

    const auto row = rows.find(selected);
    if (const auto* changed = event.as<ui::Toggle::Changed>(); changed != nullptr) {
        if (id == "pick") {
            debug.setPicking(changed->checked);
        } else if (id == "editCheck" && row != rows.end()) {
            apply(row->second.path, changed->checked ? "true" : "false");
        }

        return;
    }

    if (const auto* submitted = event.as<ui::TextEntry::Submitted>(); submitted != nullptr && id == "editText" && row != rows.end()) {
        apply(row->second.path, submitted->value);
    }
}

void InspectorWindow::apply(std::span<const std::string> edited, std::string_view text) {
    try {
        provider.set(edited, text);
        status = std::format("Set \"{}\" to {}.", Inspector::joinPath(edited), text);
        failed = false;
    } catch (const std::exception& error) {
        status = error.what();
        failed = true;
    }

    statusChanged = true;
    refreshed = -1.0;
}

} // namespace haylen::debug
