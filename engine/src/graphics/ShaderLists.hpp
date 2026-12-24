#pragma once

#include <cstddef>
#include <span>
#include <utility>
#include <vector>

namespace haylen::graphics {

// Lists that are found by their numbers, whose items stand one list after the other in one vector, so thousands of short lists take one allocation. A list that `get` returns stays valid until another item comes in.
template <typename Item> class ShaderLists final {
  public:
    // Adds an item to the list that `finish` ends.
    void add(Item item) {
        items.push_back(std::move(item));
    }

    // Ends the list of the items added since the last one ended, which takes the next number.
    void finish() {
        ends.push_back(items.size());
    }

    [[nodiscard]] std::size_t size() const noexcept {
        return ends.size();
    }

    [[nodiscard]] std::span<const Item> get(std::size_t list) const {
        const std::size_t first = list == 0 ? 0 : ends.at(list - 1);
        return std::span<const Item>(items).subspan(first, ends.at(list) - first);
    }

    // The items of every list, one list after the other.
    [[nodiscard]] std::span<const Item> getAll() const noexcept {
        return items;
    }

  private:
    std::vector<Item> items;
    std::vector<std::size_t> ends;
};

} // namespace haylen::graphics
