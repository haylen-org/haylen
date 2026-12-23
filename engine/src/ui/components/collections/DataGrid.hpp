#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "ui/Popup.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/collections/GridCollection.hpp"
#include "ui/editing/EditableText.hpp"

namespace haylen::ui {

// Rows of values under a header of columns, on the core of a collection, so a grid of a hundred thousand rows costs about what a grid of a hundred does. The app gives it the items of its list as it gives a collection, and each column shows the value of its key in each item as text, a number, a check mark or one of its options. A press on the title of a sortable column reports the order the person asks for, which the app makes by ordering its list, and the header shows the order the app sets. The person selects rows or single cells, edits the cells of editable columns in place, and moves between cells with the arrows, and every edit reports the value that the app writes into its list.
class DataGrid final : public GridCollection {
  public:
    // Whether a press selects a whole row or one cell of it.
    enum class SelectionUnit : std::uint8_t {
        Row,
        Cell,
    };

    // The column whose title the person pressed, by its key, and whether the rows go from the highest value down.
    struct Sorted {
        static constexpr std::string_view kName = "sort";

        std::string column;
        bool descending = false;

        static void describe(core::TypeBuilder<Sorted>& type) {
            type.name("DataGridSorted").category(core::TypeDescriptor::Category::Event).field<&Sorted::column>("column").field<&Sorted::descending>("descending");
        }
    };

    // The value that the person gave a cell: the item and its index from one, the key of the column, and the text of a text or choice column, the number of a number column or the state of a check column.
    struct Edited {
        static constexpr std::string_view kName = "edit";

        std::string item;
        std::size_t index = 0;
        std::string column;
        std::optional<std::string> text;
        std::optional<double> number;
        std::optional<bool> checked;

        static void describe(core::TypeBuilder<Edited>& type) {
            type.name("DataGridEdited").category(core::TypeDescriptor::Category::Event).field<&Edited::item>("item").field<&Edited::index>("index").field<&Edited::column>("column").field<&Edited::text>("text").field<&Edited::number>("number").field<&Edited::checked>("checked");
        }
    };

    DataGrid();

    static void describe(KindBuilder<DataGrid>& builder);

    // The arrows move between the cells of a grid that selects cells, and scroll a grid of rows sideways while its columns are wider than it.
    [[nodiscard]] bool usesFocusDirection(FocusDirection direction) const noexcept override {
        const bool across = direction == FocusDirection::Left || direction == FocusDirection::Right;
        return across && (unit == SelectionUnit::Cell || scrollsSideways());
    }

    // The field of the cell being edited and the fields of the filters hear the keys and the text while they edit.
    bool handleKey(InputContext& input, const KeyEvent& event) override;
    bool handleText(InputContext& input, const TextEvent& event) override;
    bool handleAction(InputContext& input, const ActionEvent& event) override;

  protected:
    void completeProperties(const PropertyReader& reader) override;
    void writeDefaultStyle(Context& context, ComponentStyle& style) const override;
    void render(Context& context, const math::Rect2D& bounds) override;
    [[nodiscard]] bool takePress(Context& context, std::size_t index, const math::Rect2D& rect, std::optional<math::Vec2> point) override;
    void paintCell(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect2D& rect) override;
    [[nodiscard]] std::optional<Sort> getSort() const override;
    void sortBy(Context& context, std::size_t column) override;

  private:
    // The cell being edited, by the id of its item and the key of its column, with the text it started from.
    struct EditedCell {
        std::string item;
        std::string column;
        std::string original;
    };

    // Returns whether the cell is the one the person selected, the whole row of a grid that selects rows.
    [[nodiscard]] bool isSelectedCell(std::size_t index, std::size_t column) const;

    // Returns where a column of a row lies, from the rectangle of its cell, and the part of it that shows beside the pinned columns.
    [[nodiscard]] math::Rect2D getCellRect(Context& context, std::size_t column, const math::Rect2D& row) const;
    [[nodiscard]] math::Rect2D getShownRect(Context& context, std::size_t column, const math::Rect2D& row) const;

    // Returns the column that holds the focus of a row, the first one that shows until the person moves to another or once the grid no longer holds it.
    [[nodiscard]] std::size_t getFocusedColumn() const;

    // Moves the focus of a grid that selects cells to the next column in the order they show, or scrolls a grid of rows sideways.
    void moveAcross(Context& context, FocusDirection direction);

    void startEditing(Context& context, std::size_t index, std::size_t column);
    void toggleCheck(Context& context, std::size_t index, std::size_t column);

    // Runs the field over the cell being edited, or the list of options of a choice column, and reports the value once the person ends the edit.
    void drawEditor(Context& context);
    void drawChoices(Context& context, std::size_t index, const GridColumns::Column& entry, const math::Rect2D& anchor);
    void finishEditing(Context& context, std::size_t index, const GridColumns::Column& entry, bool submitted);

    std::string sortColumn;
    bool sortDescending = false;
    SelectionUnit unit = SelectionUnit::Row;
    std::string selectedColumn;

    // The key of the column that the arrows move the focus of a row along, in a grid that selects cells.
    std::string focusedColumn;

    std::optional<EditedCell> edited;
    std::string editText;
    EditableText editField;
    bool editFocus = false;
    bool editInvalid = false;
    Popup choicePopup{"##choice"};
    std::vector<ChoiceItem> choices;
};

} // namespace haylen::ui

namespace haylen::core {

template <> struct EnumNames<haylen::ui::DataGrid::SelectionUnit> : EnumTable<haylen::ui::DataGrid::SelectionUnit> {
    static constexpr std::array<Entry, 2> kNames{{{"row", Value::Row}, {"cell", Value::Cell}}};
};

} // namespace haylen::core
