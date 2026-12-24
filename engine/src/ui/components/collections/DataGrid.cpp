#include "ui/components/collections/DataGrid.hpp"

#include <cmath>
#include <system_error>
#include <utility>

#include <fast_float/fast_float.h>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/CollectionSource.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/components/PopupList.hpp"

namespace haylen::ui {

DataGrid::DataGrid() : GridCollection(true, false) {}

void DataGrid::describe(KindBuilder<DataGrid>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("DataGrid").parts({"header", "cell", "scrollbar", "box", "mark", "popup"});
    describeBehavior(builder);
    describeColumns(builder);
    builder.event<Sorted>();
    builder.event<Edited>();
    builder.property<&DataGrid::sortColumn>("sortColumn", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected});
    builder.property<&DataGrid::sortDescending>("sortDescending", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = inspected});
    builder.choice<&DataGrid::unit>("selectionUnit", {.invalidation = Invalidation::kPaint, .flags = inspected});
    builder.property<&DataGrid::selectedColumn>("selectedColumn", {.invalidation = Invalidation::kPaint, .flags = inspected, .player = true});
}

// The column the rows are sorted by and the column of the selected cell must be columns of the grid.
void DataGrid::completeProperties(const PropertyReader& reader) {
    GridCollection::completeProperties(reader);
    for (const auto& [name, chosen] : {std::pair<std::string_view, const std::string*>{"sortColumn", &sortColumn}, {"selectedColumn", &selectedColumn}}) {
        if (!chosen->empty() && !getColumns().find(*chosen)) {
            reader.fail(reader.has(name) ? name : "columns", "names the column \"" + *chosen + "\", which \"columns\" does not hold");
        }
    }
}

std::optional<GridCollection::Sort> DataGrid::getSort() const {
    const std::optional<std::size_t> column = sortColumn.empty() ? std::nullopt : getColumns().find(sortColumn);
    if (!column) {
        return std::nullopt;
    }

    return Sort{.column = *column, .descending = sortDescending};
}

// A press asks for the rows from the lowest value first, or from the highest when they already go from the lowest by that column.
void DataGrid::sortBy(Context& context, std::size_t column) {
    const std::optional<Sort> sort = getSort();
    const bool descending = sort && sort->column == column && !sort->descending;
    context.emit(*this, Sorted{.column = getColumns().get(column).key, .descending = descending});
}

// The arrows act once the rows drew, and the editor draws over the rows.
void DataGrid::render(Context& context, const math::Rect2D& bounds) {
    const std::optional<FocusDirection> direction = takeFocusDirection(context);
    GridCollection::render(context, bounds);

    if (direction) {
        moveAcross(context, *direction);
    }

    if (edited) {
        drawEditor(context);
    }
}

std::size_t DataGrid::getFocusedColumn() const {
    return getColumns().find(focusedColumn).value_or(getColumns().getOrder().front());
}

bool DataGrid::usesFocusDirection(FocusDirection direction) const noexcept {
    if (unit == SelectionUnit::Row) {
        return scrollsToward(direction);
    }

    if (direction != FocusDirection::Left && direction != FocusDirection::Right) {
        return false;
    }

    const std::size_t place = getColumns().getPlace(getFocusedColumn());
    return isForward(direction) ? place + 1 < getColumns().getOrder().size() : place > 0;
}

void DataGrid::moveAcross(Context& context, FocusDirection direction) {
    if (unit == SelectionUnit::Row) {
        scrollSideways(context, direction);
        return;
    }

    const int step = Widgets::getStep(context, direction);
    const std::vector<std::size_t>& order = getColumns().getOrder();
    const std::size_t place = getColumns().getPlace(getFocusedColumn());
    const std::size_t next = step < 0 ? (place == 0 ? 0 : place - 1) : std::min(place + 1, order.size() - 1);
    focusedColumn = getColumns().get(order[next]).key;
    revealColumn(context, order[next]);
}

math::Rect2D DataGrid::getCellRect(Context& context, std::size_t column, const math::Rect2D& row) const {
    const math::Rect2D& span = getRowSpan();
    return getColumns().getColumn(context, column, {span.x, row.y, span.width, row.height}, getSidewaysOffset());
}

math::Rect2D DataGrid::getShownRect(Context& context, std::size_t column, const math::Rect2D& row) const {
    const math::Rect2D cell = getCellRect(context, column, row);
    if (getColumns().get(column).pinned) {
        return cell;
    }

    const math::Rect2D& span = getRowSpan();
    return cell.intersection(getColumns().getBody(context, {span.x, row.y, span.width, row.height}));
}

bool DataGrid::isSelectedCell(std::size_t index, std::size_t column) const {
    return isSelected(index) && (unit == SelectionUnit::Row || selectedColumn == getColumns().get(column).key);
}

// A press on the mark of an editable check column turns it, a press on an editable cell that is already selected or on a grid that selects nothing edits it, as accept does on the focused cell, and any other press of a grid that selects cells selects its cell.
bool DataGrid::takePress(Context& context, std::size_t index, const math::Rect2D& rect, std::optional<math::Vec2> point) {
    std::optional<std::size_t> column;
    if (point) {
        const math::Rect2D& span = getRowSpan();
        column = getColumns().findAt(context, {span.x, rect.y, span.width, rect.height}, getSidewaysOffset(), *point);
    } else if (unit == SelectionUnit::Cell) {
        column = getFocusedColumn();
    }

    if (!column) {
        return false;
    }

    const GridColumns::Column& entry = getColumns().get(*column);
    if (entry.editable && entry.type == GridColumns::Type::Check) {
        toggleCheck(context, index, *column);
        return true;
    }

    if (entry.editable && (!point || !selectsItems() || isSelectedCell(index, *column))) {
        startEditing(context, index, *column);
        return true;
    }

    if (unit == SelectionUnit::Row) {
        return false;
    }

    selectedColumn = entry.key;
    focusedColumn = entry.key;
    press(context, index, entry.key);
    return true;
}

void DataGrid::toggleCheck(Context& context, std::size_t index, std::size_t column) {
    const std::string& columnKey = getColumns().get(column).key;
    core::Json value;
    getSource()->readValue(index, columnKey, value);
    const bool checked = value.is_boolean() && value.get<bool>();
    context.playSound(Theme::Sound::Press);
    context.emit(*this, Edited{.item = std::string(getSource()->getId(index)), .index = index + 1, .column = columnKey, .text = std::nullopt, .number = std::nullopt, .checked = !checked});
}

// The field starts from the value of the cell as the cell shows it, and the list of a choice column opens with the value of the cell picked.
void DataGrid::startEditing(Context& context, std::size_t index, std::size_t column) {
    const GridColumns::Column& entry = getColumns().get(column);
    core::Json value;
    getSource()->readValue(index, entry.key, value);
    const std::string shown = value.is_string() || value.is_number() ? TextValue::fromJson(value, entry.key).literal : std::string();
    edited = EditedCell{.item = std::string(getSource()->getId(index)), .column = entry.key, .original = shown};
    editText = shown;
    editFocus = true;
    editInvalid = false;
    choices.clear();
    for (const std::string& option : entry.options) {
        choices.push_back(ChoiceItem{.id = option, .text = TextValue{.literal = option}});
    }

    context.requestFrame();
}

// The edit ends without a value once its row leaves the view or the app removes its item or its column.
void DataGrid::drawEditor(Context& context) {
    const std::optional<std::size_t> column = getColumns().find(edited->column);
    const std::optional<std::size_t> index = findCellIndex(edited->item);
    const CollectionCell* cell = index ? findCell(*index) : nullptr;
    const std::optional<math::Rect2D> row = cell != nullptr ? cell->getBounds(context) : std::nullopt;
    if (!row || !column) {
        edited.reset();
        return;
    }

    const GridColumns::Column& entry = getColumns().get(*column);
    const math::Rect2D area = getShownRect(context, *column, *row);
    context.pushId("##edit");
    if (entry.type == GridColumns::Type::Choice) {
        drawChoices(context, *index, entry, area);
        context.popId();
        return;
    }

    const platform::TextInput::Keyboard keyboard = entry.type == GridColumns::Type::Number ? platform::TextInput::Keyboard::Decimal : platform::TextInput::Keyboard::Text;
    const EditableText::Options options{.input = {.keyboard = keyboard, .returnKey = platform::TextInput::ReturnKey::Done, .capitalization = platform::TextInput::Capitalization::None}, .focus = std::exchange(editFocus, false), .invalid = editInvalid};
    const EditableText::Result typed = editField.update(context, area, {}, editText, options);
    context.popId();
    context.getAccessibility().addValuePart(context, typed.item, area, platform::AccessibilityElement::Role::TextField, context.getText(entry.text), editText, platform::AccessibilityElement::Activate);

    if (typed.changed) {
        context.playSound(Theme::Sound::Type);
    }

    if (typed.changed && entry.type == GridColumns::Type::Number) {
        double parsed = 0.0;
        const auto [end, error] = fast_float::from_chars(editText.data(), editText.data() + editText.size(), parsed);
        editInvalid = error != std::errc{} || end != editText.data() + editText.size() || !std::isfinite(parsed);
    }

    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    editField.paintAlone(painter, context);
    context.play(list);

    if (typed.submitted) {
        finishEditing(context, *index, entry, true);
    } else if (typed.ended) {
        finishEditing(context, *index, entry, false);
    }
}

// The list of options hangs from the cell, and closing it without a pick ends the edit without a value.
void DataGrid::drawChoices(Context& context, std::size_t index, const GridColumns::Column& entry, const math::Rect2D& anchor) {
    if (std::exchange(editFocus, false)) {
        choicePopup.open(context);
    }

    const std::optional<std::string> picked = PopupList::draw(context, choicePopup, choices, edited->original, anchor, anchor.width);
    if (picked) {
        editText = *picked;
        finishEditing(context, index, entry, true);
        return;
    }

    if (!choicePopup.isOpen(context)) {
        edited.reset();
    }
}

// A number that does not read keeps a submitted edit open and drops one that lost the focus. A value equal to the one the cell started from reports nothing.
void DataGrid::finishEditing(Context& context, std::size_t index, const GridColumns::Column& entry, bool submitted) {
    if (editInvalid && submitted) {
        editFocus = true;
        return;
    }

    const bool unchanged = editInvalid || editText == edited->original;
    edited.reset();
    if (unchanged) {
        return;
    }

    Edited event{.item = std::string(getSource()->getId(index)), .index = index + 1, .column = entry.key, .text = std::nullopt, .number = std::nullopt, .checked = std::nullopt};
    if (entry.type == GridColumns::Type::Number) {
        double parsed = 0.0;
        static_cast<void>(fast_float::from_chars(editText.data(), editText.data() + editText.size(), parsed));
        event.number = parsed;
    } else {
        event.text = editText;
    }

    context.emit(*this, event);
}

bool DataGrid::handleKey(InputContext& input, const KeyEvent& event) {
    return editField.handleKey(event) || GridCollection::handleKey(input, event);
}

bool DataGrid::handleText(InputContext& input, const TextEvent& event) {
    return editField.handleText(event) || GridCollection::handleText(input, event);
}

bool DataGrid::handleAction(InputContext& input, const ActionEvent& event) {
    return editField.handleAction(event) || GridCollection::handleAction(input, event);
}

// Check columns show the mark of the boolean of each item, and a grid that selects cells marks its selected cell and the cell that the arrows reach in the focused row. What lies in the body is clipped to it, as its cells are.
void DataGrid::paintCell(Painter& painter, Context& context, const CollectionCell& cell, const math::Rect2D& rect) {
    const std::size_t index = cell.getIndex();
    const GridColumns& shown = getColumns();
    const float radius = context.getMetric(Theme::Metric::CellRadius);
    const std::size_t focusedPlace = getFocusedColumn();
    for (const std::size_t column : shown.getOrder()) {
        const GridColumns::Column& entry = shown.get(column);
        const bool selectedHere = unit == SelectionUnit::Cell && isSelectedCell(index, column);
        const bool focusedHere = unit == SelectionUnit::Cell && getFocusedIndex() == index && focusedPlace == column;
        if (entry.type != GridColumns::Type::Check && !selectedHere && !focusedHere) {
            continue;
        }

        const math::Rect2D area = getShownRect(context, column, rect);
        if (area.isEmpty()) {
            continue;
        }

        painter.pushClip(area);
        if (selectedHere) {
            painter.drawOutline(area, radius, context.getMetric(Theme::Metric::BorderWidth) * 2.0F, context.getColor(Theme::Color::Accent));
        }

        if (focusedHere && !selectedHere) {
            painter.drawOutline(area, radius, context.getMetric(Theme::Metric::FocusWidth), context.getColor(Theme::Color::Focus));
        }

        if (entry.type == GridColumns::Type::Check) {
            const float size = context.getMetric(Theme::Metric::IconSize);
            const math::Rect2D cellRect = getCellRect(context, column, rect);
            core::Json value;
            getSource()->readValue(index, entry.key, value);
            Widgets::paintCheckMark(painter, context, math::Rect2D::fromCenter(cellRect.getCenter(), {size, size}), value.is_boolean() && value.get<bool>(), getPartStyle("box"), getPartStyle("mark"));
        }

        painter.popClip();
    }
}

void DataGrid::writeDefaultStyle(Context& context, ComponentStyle& style) const {
    GridCollection::writeDefaultStyle(context, style);
    Popup::writeDefaultSurface(context, style);
}

} // namespace haylen::ui
