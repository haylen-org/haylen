#pragma once

#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/ui/ItemStack.hpp"

namespace haylen::ui {

class Context;

// The rows that a list-like kind draws in a frame, so a long list costs what its view shows: the rows in view with as many again before and after them, which the focus moves on to, the first and the last row, where the focus enters, and the row that holds the focus with the one before and the one after it, since an item that stops drawing loses the focus and the focus moves on to them wherever the wheel scrolled the list. While a screen reader lists the rows, every row draws.
class RowWindow final {
  public:
    // The part of a list along its height that the rows of a frame reach into, in UI units.
    struct Reach {
        float top = 0.0F;
        float bottom = 0.0F;
    };

    [[nodiscard]] static Reach getReach(Context& context);

    // Chooses the rows of a frame, in their order: those from the first to the one before the last, both ends of a list of the count and the rows that `kept` names with their neighbors.
    void choose(std::size_t first, std::size_t last, std::size_t count, std::initializer_list<std::optional<std::size_t>> kept);

    [[nodiscard]] std::span<const std::size_t> getRows() const noexcept {
        return rows;
    }

    // Returns the row that held the focus in the last frame, which rows that an app replaced keep by its id. The function `getId` returns the id of a row.
    template <typename GetId> [[nodiscard]] std::optional<std::size_t> findFocused(std::size_t count, const GetId& getId) {
        const bool stays = !focused.empty() && focusedIndex < count && getId(focusedIndex) == focused;
        for (std::size_t index = 0; !focused.empty() && !stays && index < count; ++index) {
            if (getId(index) == focused) {
                focusedIndex = index;
                return index;
            }
        }

        return stays ? std::optional(focusedIndex) : std::nullopt;
    }

    // Starts the rows of a frame, none of which holds the focus until one of them is noted.
    void begin() noexcept {
        found = false;
    }

    // Notes the row that draws as an item, which holds the focus when the item does.
    void note(Context& context, ItemStack::Id item, std::size_t index, std::string_view id);

    // Ends the rows of the frame, and forgets the row of a focus that went elsewhere.
    void end() noexcept;

  private:
    std::vector<std::size_t> rows;
    std::string focused;
    std::size_t focusedIndex = 0;
    bool found = false;
};

} // namespace haylen::ui
