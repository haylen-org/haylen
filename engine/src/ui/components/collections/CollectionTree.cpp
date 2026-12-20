#include "ui/components/collections/CollectionTree.hpp"

#include <algorithm>
#include <utility>

namespace haylen::ui {

// The rows point into the items, so they go with the items they list until the next refresh lists the new ones.
void CollectionTree::setItems(std::vector<Item> value) {
    rows.clear();
    loading.clear();
    items = std::move(value);
    dirty = true;
}

void CollectionTree::setExpanded(std::set<std::string, std::less<>> value) {
    expanded = std::move(value);
    dirty = true;
}

bool CollectionTree::toggle(std::string_view item) {
    dirty = true;
    if (const auto found = expanded.find(item); found != expanded.end()) {
        expanded.erase(found);
        return false;
    }

    expanded.emplace(item);
    return true;
}

bool CollectionTree::refresh() {
    if (!dirty) {
        return false;
    }

    dirty = false;
    rows.clear();
    loading.clear();
    addRows(items, 0);
    return true;
}

void CollectionTree::addRows(const std::vector<Item>& branch, std::uint16_t depth) {
    for (const Item& item : branch) {
        const bool parent = !item.children.empty() || item.loads;
        const bool open = parent && expanded.contains(item.id);
        rows.push_back({.item = &item, .depth = depth, .parent = parent, .open = open, .loading = false});

        if (open && item.loads) {
            rows.push_back({.item = &item, .depth = static_cast<std::uint16_t>(depth + 1), .parent = false, .open = false, .loading = true});
            loading.push_back(item.id);
        } else if (open) {
            addRows(item.children, static_cast<std::uint16_t>(depth + 1));
        }
    }
}

std::span<const std::string> CollectionTree::takeLoads() {
    // clang-format off
    std::erase_if(requested, [&](const std::string& item) {
        return std::ranges::find(loading, item) == loading.end();
    });
    // clang-format on

    asked.clear();
    for (const std::string& item : loading) {
        if (requested.insert(item).second) {
            asked.push_back(item);
        }
    }

    return asked;
}

} // namespace haylen::ui
