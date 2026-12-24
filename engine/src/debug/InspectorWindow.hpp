#pragma once

#include <cstddef>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/debug/TypeInspector.hpp"
#include "haylen/debug/Window.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::debug {

class DebugPlugin;

// The inspector window of the debug tools: a line that says what the window holds, or what the last edit did, a switch of the pick on the screen in development, and a tree table of the roots of `Inspector` whose rows open into the values they hold, with an `inspector` node under it for the fields of the selected value under the titles of their groups, each in the editor of its type with the hint, the range and the unit of its property, a toggle for a boolean, a choice for an enum, a swatch for a color, a field for each number of a vector or a rotation and a field for a number or a string, which set the value in place and undo as the edits of that node do. The root of the selected value shows it on the screen where it can, such as the box of a mesh of 3D. The open rows refresh a few times per second by the real time of the frames into storage that the window keeps for each open row, and the table takes new rows only when a value changed, so a refresh that finds the same values allocates nothing, and nothing runs while the window is closed.
class InspectorWindow final : public Window {
  public:
    static constexpr std::string_view kTitle = "Inspector";
    static constexpr double kRefreshSeconds = 0.25;
    static constexpr math::Vec2 kSize{460.0F, 1000.0F};
    // The least heights of the table and of the editor under it, which grow in the same proportion into the room that the window has.
    static constexpr float kTableHeight = 240.0F;
    static constexpr float kFieldsHeight = 120.0F;
    static constexpr std::string_view kOpenRoot = "scenes";
    static constexpr std::string_view kHint = "The values of the app. Select a value to change it, and the app shows the change where it reads that value.";
    static constexpr std::string_view kEditorHint = "Select a value above to edit it here.";
    static constexpr std::string_view kPickLabel = "Pick on the screen";

    // The window lists the values of the inspector, and offers the pick on the screen when `development` is on.
    InspectorWindow(DebugPlugin& plugin, TypeInspector& values, bool development) noexcept : debug(plugin), inspector(values), picks(development) {}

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

    // Sets the value at the path through the inspector, as the editor does, and shows what it set, or why the setter refused it, in the line of the window.
    void apply(std::span<const std::string> edited, std::string_view text);

    // Moves the selection of 3D of the pick to the transform in the space of its parent, and shows where it stands, or why what moves it refused, in the line of the window.
    void move(Picking& picking, const math::Mat4& transform);

    // Shows a text in the line of the window until the next edit, or the hint for an empty one.
    void tell(std::string_view text);

  private:
    // The type of the entry and of the editor of a color.
    static constexpr std::string_view kColorType = "color";

    // The values that the row of an id holds as the last refresh listed them, with the id of each value, and as the table shows them.
    struct Branch {
        Inspector::Listing listing;
        std::vector<std::string> ids;
        std::string error;
        std::vector<Inspector::Entry> shown;
        std::string shownError;
        bool visited = false;
    };

    // A row of the table, with the keys from the root to its value, the id of the branch that lists it and what the last refresh listed there.
    struct Row {
        std::vector<std::string> path;
        std::string branch;
        Inspector::Entry entry;
    };

    [[nodiscard]] static bool isSame(const std::vector<Inspector::Entry>& first, const std::vector<Inspector::Entry>& second) noexcept;

    // Appends the key of the entry at the index to the id of the branch that lists it, as the id of a row that no other row of the table has.
    static void appendId(std::string& id, std::span<const Inspector::Entry> entries, std::size_t index);

    // Lists the values at the first `depth` keys of the path into the branch of the id, and the branches of its open rows below it, and returns whether any of them changed.
    bool listBranch(std::size_t depth, const std::string& id);

    // Writes the items of the branch of the id, with those of its open rows below them, and the rows they show.
    void writeItems(const std::string& id, std::size_t depth, core::Json& items);
    void refresh(ui::Gui& gui);
    void showEditor(ui::Gui& gui);

    // The entries that the editor shows as fields, in the order of their groups.
    [[nodiscard]] static std::vector<const Inspector::Entry*> listFields(const std::vector<Inspector::Entry>& entries);
    [[nodiscard]] static core::Json describeField(const Inspector::Entry& entry, const std::string& name, std::string_view type);

    // The type of the editor of the field of an entry, or nothing for a value that holds others or that no editor takes, and the value of the field.
    [[nodiscard]] static std::string_view getFieldType(const Inspector::Entry& entry) noexcept;

    // The numbers of a vector or a rotation of the type, or 0 for another type.
    [[nodiscard]] static std::size_t getAxisCount(std::string_view type) noexcept;
    [[nodiscard]] static std::optional<core::Json> readField(const Inspector::Entry& entry, std::string_view type);

    // Sets the field that the person edited to the value that the editor holds now.
    void applyField(ui::Gui& gui, const std::string& property);

    DebugPlugin& debug;
    TypeInspector& inspector;
    bool picks = false;
    double elapsed = 0.0;
    double refreshed = -1.0;

    // The branches of the open rows and the rows that the table shows by their ids, the keys of the branch that lists, the open rows and the selected row.
    std::map<std::string, Branch, std::less<>> branches;
    std::map<std::string, Row, std::less<>> rows;
    std::vector<std::string> path;
    std::set<std::string, std::less<>> expanded;
    std::string selected;

    // The branch whose fields the editor shows, the keys of the fields by the names of their properties, and the properties that the editor shows.
    std::string fieldsBranch;
    std::vector<std::string> fieldKeys;
    core::Json shownFields;

    // What the last edit did, or why the setter refused it, which shows in place of the hint until the window closes.
    std::string status;
    bool failed = false;
    bool statusChanged = false;
    bool shownPicking = false;
};

} // namespace haylen::debug
