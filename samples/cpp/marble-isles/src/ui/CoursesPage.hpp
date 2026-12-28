#pragma once

#include <cstddef>

#include "ui/Page.hpp"

namespace marble {

// The choice of a course: its name, the stars that the player earned on it and the best time, with the course itself in the world behind them.
class CoursesPage final : public Page {
  public:
    CoursesPage(haylen::core::Engine& owner, std::size_t first) noexcept : Page(owner), selected(first) {}

    // Tells that the player turned to another course.
    haylen::core::Signal<std::size_t> turned;

    void appear(haylen::core::Engine& owner) override;

    [[nodiscard]] std::size_t getSelected() const noexcept {
        return selected;
    }

  protected:
    [[nodiscard]] haylen::core::Json makeTree() override;
    bool press(std::string_view id) override;

  private:
    [[nodiscard]] bool isOpen() const;
    void show();

    std::size_t selected = 0;
};

} // namespace marble
