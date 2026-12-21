#pragma once

#include <string>
#include <string_view>

namespace haylen::ui {
class UiPlugin;
} // namespace haylen::ui

namespace haylen::debug {

// The texts of the console commands that inspect the GUIs of the app: the tree of every mounted GUI with the place, the states and the paint records of its nodes, the style of a node with the layer that gave each value, the path of the focus with the targets that the search of the focus sees, and the log of the events of the nodes.
class GuiCommands final {
  public:
    GuiCommands() = delete;

    [[nodiscard]] static std::string describeTree(ui::UiPlugin& ui);
    // Throws `std::invalid_argument` when no mounted GUI has a node with the id.
    [[nodiscard]] static std::string describeStyle(ui::UiPlugin& ui, std::string_view id);
    [[nodiscard]] static std::string describeFocus(ui::UiPlugin& ui);
    [[nodiscard]] static std::string describeEvents(ui::UiPlugin& ui);

  private:
    static void appendLine(std::string& text, std::string_view line);
};

} // namespace haylen::debug
