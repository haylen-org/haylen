#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <vector>

#include "haylen/ui/InteractionState.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

// The rows a list-like kind shows, which its paint holds, and the rows under the pointer and held, which its highlight shows. A kind that shows only the rows in view lists them every frame and records its paint again only once they change, such as when it scrolls past a row, in storage that frames reuse.
class ShownRows final {
  public:
    // Starts the rows of a frame and forgets the states of the last one.
    void begin() noexcept {
        pending.clear();
        hovered.reset();
        pressed.reset();
    }

    // Lists a row the frame shows, with the state its item reported.
    void show(std::size_t row, const Widgets::Interaction& state) {
        pending.push_back(row);
        if (state.isHovered()) {
            hovered = row;
        }

        if (state.isPressed()) {
            pressed = row;
        }
    }

    // Ends the rows of the frame and returns whether they differ from those the paint holds, which they then replace.
    [[nodiscard]] bool commit() {
        if (pending == rows) {
            return false;
        }

        std::swap(pending, rows);
        return true;
    }

    [[nodiscard]] std::span<const std::size_t> getRows() const noexcept {
        return rows;
    }

    // Returns the state of a row in the last frame it drew, for its highlight.
    [[nodiscard]] InteractionState getState(std::size_t row) const noexcept {
        InteractionState state;
        state.set(InteractionState::State::Hovered, hovered == row);
        state.set(InteractionState::State::Pressed, pressed == row);
        return state;
    }

  private:
    std::vector<std::size_t> rows;
    std::vector<std::size_t> pending;
    std::optional<std::size_t> hovered;
    std::optional<std::size_t> pressed;
};

} // namespace haylen::ui
