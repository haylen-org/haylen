#pragma once

#include <cstdint>
#include <functional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::ui {

// Nested items whose open branches flatten into the rows of a collection, for the kinds that show a tree in rows. An item opens and closes by its id, and an open item that has children the app did not give yet shows one row that stands for them while they load, which the tree asks for once until the app gives them.
class CollectionTree final {
  public:
    // An item: its id, the values that its row shows, the items inside it and whether it has children that the app did not give yet.
    struct Item {
        std::string id;
        core::Json values = core::Json::object();
        std::vector<Item> children{};
        bool loads = false;
    };

    // A row that shows, with its item, the depth of the item and whether the item holds others and is open, or the row that stands for the children of its open item while they load.
    struct Row {
        const Item* item = nullptr;
        std::uint16_t depth = 0;
        bool parent = false;
        bool open = false;
        bool loading = false;
    };

    // Takes the items, whose rows show from the next refresh.
    void setItems(std::vector<Item> value);
    [[nodiscard]] const std::vector<Item>& getItems() const noexcept {
        return items;
    }

    // The ids of the open items, which may name items that the tree does not hold yet, so an item opens once the app gives it.
    void setExpanded(std::set<std::string, std::less<>> value);
    [[nodiscard]] const std::set<std::string, std::less<>>& getExpanded() const noexcept {
        return expanded;
    }

    // Opens a closed item and closes an open one, and returns whether it is open now.
    bool toggle(std::string_view item);

    // Lists the rows again once the items or the open items changed, and returns whether they changed.
    bool refresh();

    [[nodiscard]] const std::vector<Row>& getRows() const noexcept {
        return rows;
    }

    // Whether an open item of the rows loads its children.
    [[nodiscard]] bool hasLoads() const noexcept {
        return !loading.empty();
    }

    // The open items that load their children and that the tree did not ask for since they last loaded, which it asks for now. An item that the app gave children, or that closed, is asked for again once it loads again.
    [[nodiscard]] std::span<const std::string> takeLoads();

  private:
    void addRows(const std::vector<Item>& branch, std::uint16_t depth);

    std::vector<Item> items;
    std::set<std::string, std::less<>> expanded;
    std::vector<Row> rows;
    bool dirty = true;

    // The open items that load their children, those that the tree asked for, and those it asks for now.
    std::vector<std::string> loading;
    std::set<std::string, std::less<>> requested;
    std::vector<std::string> asked;
};

} // namespace haylen::ui
