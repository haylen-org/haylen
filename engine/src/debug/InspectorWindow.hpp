#pragma once

#include <map>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/debug/DebugWindow.hpp"
#include "haylen/debug/Inspector.hpp"

namespace haylen::debug {

class DebugPlugin;

// The inspector window of the debug tools: a line that says what the window holds, or what the last edit did, a switch of the pick on the screen in development, and a tree table of the roots of `Inspector` whose rows open into the values they hold, with an editor under it for the value of the selected row, a switch for a boolean and a field for a number or a string, which set the value in place. The open rows refresh a few times per second by the real time of the frames into storage that the window keeps for each open row, and the table takes new rows only when a value changed, so a refresh that finds the same values allocates nothing, and nothing runs while the window is closed.
class InspectorWindow final : public DebugWindow {
  public:
    static constexpr std::string_view kTitle = "Inspector";
    static constexpr double kRefreshSeconds = 0.25;
    static constexpr math::Vec2 kSize{460.0F, 1000.0F};
    static constexpr float kTableHeight = 560.0F;
    static constexpr std::string_view kOpenRoot = "scenes";
    static constexpr std::string_view kHint = "The values of the app. Select a value to change it, and the app shows the change where it reads that value.";
    static constexpr std::string_view kPickLabel = "Pick on the screen";

    // The window lists the values of the provider, and offers the pick on the screen when `development` is on.
    InspectorWindow(DebugPlugin& plugin, Inspector::Provider& values, bool development) noexcept : debug(plugin), provider(values), picks(development) {}

    [[nodiscard]] std::string_view getTitle() const override {
        return kTitle;
    }
    [[nodiscard]] bool isShown() const override;
    [[nodiscard]] math::Vec2 getSize() const override {
        return kSize;
    }
    [[nodiscard]] Side getSide() const override {
        return Side::End;
    }

    [[nodiscard]] core::Json buildBody() override;
    void update(ui::Gui& gui, double seconds) override;
    void hear(ui::Gui& gui, const ui::NodeEvent& event) override;
    void close() override;

    // Sets the value at the path through the provider, as the editor does, and shows what it set, or why the setter refused it, in the line of the window.
    void apply(std::span<const std::string> edited, std::string_view text);

  private:
    // The values that the row of an id holds as the last refresh listed them, with the id of each value, and as the table shows them.
    struct Branch {
        Inspector::Listing listing;
        std::vector<std::string> ids;
        std::string error;
        std::vector<Inspector::Entry> shown;
        std::string shownError;
        bool visited = false;
    };

    // A row of the table, with the keys from the root to its value and what the last refresh listed there.
    struct Row {
        std::vector<std::string> path;
        Inspector::Entry entry;
    };

    [[nodiscard]] static bool isSame(const std::vector<Inspector::Entry>& first, const std::vector<Inspector::Entry>& second) noexcept;

    // Lists the values at the first `depth` keys of the path into the branch of the id, and the branches of its open rows below it, and returns whether any of them changed.
    bool listBranch(std::size_t depth, const std::string& id);

    // Writes the items of the branch of the id, with those of its open rows below them, and the rows they show.
    void writeItems(const std::string& id, std::size_t depth, core::Json& items);
    void refresh(ui::Gui& gui);
    void showEditor(ui::Gui& gui);

    DebugPlugin& debug;
    Inspector::Provider& provider;
    bool picks = false;
    double elapsed = 0.0;
    double refreshed = -1.0;

    // The branches of the open rows and the rows that the table shows by their ids, the keys of the branch that lists, the open rows and the selected row.
    std::map<std::string, Branch, std::less<>> branches;
    std::map<std::string, Row, std::less<>> rows;
    std::vector<std::string> path;
    std::set<std::string, std::less<>> expanded;
    std::string selected;
    std::string editedRow;

    // What the last edit did, or why the setter refused it, which shows in place of the hint until the window closes.
    std::string status;
    bool failed = false;
    bool statusChanged = false;
    bool shownPicking = false;
};

} // namespace haylen::debug
