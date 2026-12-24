#pragma once

#include <string>
#include <string_view>

namespace haylen::ui {
class Surface;
class Ui;
} // namespace haylen::ui

namespace haylen::debug {

// The texts of the console commands that inspect the GUIs of the app, on the screen and on every surface: the tree of every mounted GUI with the place, the states and the paint records of its nodes, the style of a node with the layer that gave each value, the path of the focus with the targets that the search of the focus sees, the log of the events of the nodes, and the counters of the layout, the style and the paint of the last frame.
class GuiCommands final {
  public:
    GuiCommands() = delete;

    [[nodiscard]] static std::string describeTree(ui::Ui& ui);
    // Throws `std::invalid_argument` when no mounted GUI has a node with the id.
    [[nodiscard]] static std::string describeStyle(ui::Ui& ui, std::string_view id);
    [[nodiscard]] static std::string describeFocus(ui::Ui& ui);
    [[nodiscard]] static std::string describeEvents(ui::Ui& ui);
    [[nodiscard]] static std::string describeCounters(ui::Ui& ui);

  private:
    [[nodiscard]] static std::string describeSurface(const ui::Surface* surface);
    static void appendLine(std::string& text, std::string_view line);
};

} // namespace haylen::debug
