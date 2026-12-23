#include "ui/components/collections/GridCollection.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <utility>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/CollectionCell.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/ScrollPhysics.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Transform.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/input/GestureArena.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"

namespace haylen::ui {

GridCollection::GridCollection(bool sortsAndEdits, bool indenting) : indents(indenting), columns(sortsAndEdits) {}

void GridCollection::readColumns(PropertyReader& reader, std::string_view name, Invalidation what) {
    columns.read(reader, name, what);
}

core::Json GridCollection::writeColumns(std::string_view) const {
    return columns.write();
}

void GridCollection::readFilters(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!value->is_object()) {
        reader.fail(name, "must be a table of the texts of the filters by the keys of their columns");
    }

    for (const auto& [column, text] : value->items()) {
        if (!text.is_string()) {
            reader.fail(name, "gives the column \"" + column + "\" a filter that is not a string");
        }
    }

    filterTexts = *value;
}

core::Json GridCollection::writeFilters(std::string_view) const {
    return filterTexts;
}

// New columns give the collection the type of their rows, and every filter names a filterable column.
void GridCollection::completeProperties(const PropertyReader& reader) {
    Collection::completeProperties(reader);
    if (columns.size() == 0) {
        reader.fail("columns", "must hold at least one column");
    }

    // The filters that the app names must belong to filterable columns, and new columns drop the filters of the columns they no longer hold.
    for (auto entry = filterTexts.begin(); entry != filterTexts.end();) {
        const std::optional<std::size_t> column = columns.find(entry.key());
        if (column && columns.get(*column).filterable) {
            ++entry;
        } else if (reader.has("filters")) {
            reader.fail("filters", "names the column \"" + entry.key() + "\", which is not a filterable column");
        } else {
            entry = filterTexts.erase(entry);
        }
    }

    if (reader.has("columns") || reader.has("filters")) {
        matchFilters();
    }

    // A press that drags a title ends with the columns it started on.
    if (reader.has("columns")) {
        titleDrag.reset();
        setTypes(columns.buildTypes(indents));
    }
}

// Only the field of a filter edits while the focus is on the grid, so the keys and the text go to the field that edits.
bool GridCollection::handleKey(InputContext&, const KeyEvent& event) {
    const auto taken = [&event](Filter& filter) { return filter.field.handleKey(event); };
    return std::ranges::any_of(filters, taken);
}

bool GridCollection::handleText(InputContext&, const TextEvent& event) {
    const auto taken = [&event](Filter& filter) { return filter.field.handleText(event); };
    return std::ranges::any_of(filters, taken);
}

bool GridCollection::handleAction(InputContext&, const ActionEvent& event) {
    const auto taken = [&event](Filter& filter) { return filter.field.handleAction(event); };
    return std::ranges::any_of(filters, taken);
}

void GridCollection::matchFilters() {
    std::vector<Filter> matched(columns.size());
    for (std::size_t column = 0; column < columns.size(); ++column) {
        const std::string& columnKey = columns.get(column).key;
        const auto previous = std::ranges::find_if(filters, [&](const Filter& filter) { return filter.key == columnKey; });
        if (previous != filters.end()) {
            matched[column] = std::move(*previous);
        }

        matched[column].key = columnKey;
        const auto text = filterTexts.find(columnKey);
        matched[column].text = text == filterTexts.end() ? std::string() : text->get<std::string>();
    }

    filters = std::move(matched);
}

// A press on a title moves its column once its drag wins, and otherwise sorts by the column as a tap, while the rows scroll.
GestureInterest GridCollection::getGestureInterest(const PointerEvent& down) const {
    GestureInterest interest = Collection::getGestureInterest(down);
    if (drawnTitles.contains(down.position)) {
        return {.tap = true, .dragSource = true, .penScrolls = interest.penScrolls};
    }

    interest.scrollsHorizontally = interest.scrollsHorizontally || sideways.getMaximum() > 0.0;
    interest.gliding = interest.gliding || sideways.isGliding();
    return interest;
}

math::Vec2 GridCollection::measureContent(LayoutContext& layoutPass, const Constraints& constraints) {
    const math::Vec2 shown = Collection::measureContent(layoutPass, constraints);
    return {shown.x, shown.y + columns.getHeaderHeight(layoutPass.getContext())};
}

void GridCollection::arrangeContent(LayoutContext& layoutPass, const math::Rect2D& bounds) {
    const float header = std::min(bounds.height, columns.getHeaderHeight(layoutPass.getContext()));
    Collection::arrangeContent(layoutPass, {bounds.x, bounds.y + header, bounds.width, bounds.height - header});
}

// The header draws before the rows, so its titles and filters come first in the order of the focus, and the rows take the rest of the grid. A scroll bar that comes or goes as the rows draw and a scroll sideways move the titles from the next frame, as they move the cells.
void GridCollection::render(Context& context, const math::Rect2D& bounds) {
    const math::Rect2D header = getHeader(context, bounds);
    const math::Rect2D titles = getTitles(context, header);
    const math::Rect2D rows{bounds.x, header.getBottom(), bounds.width, bounds.getBottom() - header.getBottom()};
    rowSpan = getCellSpan(context, rows);
    drawnTitles = titles;
    followSideways(context, rows);
    drawTitles(context, titles);

    if (columns.hasFilters()) {
        drawFilters(context, {header.x, titles.getBottom(), header.width, header.getBottom() - titles.getBottom()});
    }

    Collection::render(context, rows);

    if (titleDrag) {
        paintTitleDrag(context, {titles.x, titles.y, titles.width, rows.getBottom() - titles.y});
    }

    const math::Rect2D next = getHeader(context, bounds).translated(-bounds.getMin());
    const float offset = getSidewaysOffset();
    if (next != paintedHeader || offset != paintedOffset) {
        invalidatePaint();
    }
}

math::Rect2D GridCollection::getHeader(Context& context, const math::Rect2D& content) const {
    const math::Rect2D span = getCellSpan(context, content);
    return {span.x, content.y, span.width, std::min(content.height, columns.getHeaderHeight(context))};
}

math::Rect2D GridCollection::getTitles(Context& context, const math::Rect2D& header) {
    return {header.x, header.y, header.width, std::min(header.height, GridColumns::getTitleHeight(context))};
}

// The columns that are not pinned move on the pixels of the screen with the physics of the collection, and the rows fade along the edges past which they continue, the start only where no pinned column covers what scrolls under it. The rows paint as pictures that cannot stretch sideways, so they stop at their ends where the physics stretches. A mirrored grid starts at its right end, so its offset counts from there while the wheel counts from the left.
void GridCollection::followSideways(Context& context, const math::Rect2D& rows) {
    const ScrollPhysics finger = context.getScrollPhysics(getScrollPhysics(), true);
    sideways.setPhysics(finger, context.getScrollPhysics(getScrollPhysics(), false), false, finger != ScrollPhysics::Stretch);
    const float body = std::max(0.0F, rowSpan.width - columns.getPinnedWidth());
    sideways.setRange(columns.getScrollRange(rowSpan.width), body);

    const ItemStack::Id area = context.getId("##sideways");
    const bool underPointer = getPointerState().isOver();
    const bool mirrored = context.isRightToLeft();
    const double position = mirrored ? sideways.getMaximum() - sideways.getOffset() : sideways.getOffset();
    const Context::WheelScroll wheel = context.takeWheel(area, rows, true, position, sideways.getMaximum(), underPointer);
    sideways.follow(wheel, mirrored ? 1.0 : -1.0);
    sidewaysFinger.follow(context, sideways, area, rows, true, underPointer, mirrored);
    sideways.update(context.getDeltaSeconds());

    if (sideways.isMoving()) {
        context.requestFrame();
    }

    const double shown = std::clamp(sideways.getOffset(), 0.0, sideways.getMaximum());
    setCrossScroll(columns.getPinnedWidth() > 0.0F ? 0.0 : shown, sideways.getMaximum() - shown);
}

// The part of a row that holds the columns that are not pinned moves back by the scroll, toward the side the UI starts.
void GridCollection::prepareCell(Context& context, CollectionCell& cell) {
    Component* scrolled = cell.findPart(GridColumns::kScrolledPart);
    if (scrolled == nullptr) {
        return;
    }

    const LayoutContext layout(context);
    const float applied = layout.roundX(getSidewaysOffset());
    scrolled->getTransform()->offset.x = context.isRightToLeft() ? applied : -applied;
}

void GridCollection::revealColumn(Context& context, std::size_t column) {
    if (columns.get(column).pinned) {
        return;
    }

    const math::Rect2D shown = columns.getColumn(context, column, rowSpan, getSidewaysOffset());
    const math::Rect2D body = columns.getBody(context, rowSpan);
    const float before = context.isRightToLeft() ? shown.getRight() - body.getRight() : body.x - shown.x;
    const float after = context.isRightToLeft() ? body.x - shown.x : shown.getRight() - body.getRight();
    double target = sideways.getOffset();
    if (before > 0.0F) {
        target -= before;
    } else if (after > 0.0F) {
        target += after;
    }

    sideways.animateTo(std::clamp(target, 0.0, sideways.getMaximum()));
    context.requestFrame();
}

void GridCollection::scrollSideways(Context& context, int step) {
    const double target = sideways.getOffset() + static_cast<double>(step) * context.getMetric(Theme::Metric::ScrollLine);
    sideways.animateTo(std::clamp(target, 0.0, sideways.getMaximum()));
    context.requestFrame();
}

// The handles at the ends of the resizable titles come after the titles, so they lie over them and a press on the edge between two columns resizes. A sortable title is a button, which screen readers read as selected while the rows are sorted by its column, and any other title reads as a heading.
void GridCollection::drawTitles(Context& context, const math::Rect2D& titles) {
    AccessibilityTree& accessibility = context.getAccessibility();
    const std::optional<Sort> sort = getSort();
    const float offset = getSidewaysOffset();
    const math::Rect2D body = columns.getBody(context, titles);
    pendingStates.assign(columns.size(), InteractionState{});

    for (const std::size_t column : columns.getOrder()) {
        const GridColumns::Column& entry = columns.get(column);
        const math::Rect2D placed = columns.getColumn(context, column, titles, offset);
        const math::Rect2D area = entry.pinned ? placed : placed.intersection(body);
        context.pushId(entry.key);
        if (!entry.sortable && !entry.movable) {
            if (accessibility.isEnabled()) {
                accessibility.addElement(context, context.getId("##title"), area, platform::AccessibilityElement::Role::Heading, context.getText(entry.text));
            }

            context.popId();
            continue;
        }

        // Only a sortable title takes the focus, since a drag moves the others.
        const bool navigable = entry.sortable;

        const Widgets::Interaction state = Widgets::interact(context, area, 0.0F, "##title", navigable);
        if (accessibility.isEnabled() && entry.sortable) {
            const std::uint8_t states = sort && sort->column == column ? platform::AccessibilityElement::Selected : 0;
            accessibility.addPart(context, state.id, area, platform::AccessibilityElement::Role::Button, context.getText(entry.text), states);
        } else if (accessibility.isEnabled()) {
            accessibility.addElement(context, state.id, area, platform::AccessibilityElement::Role::Heading, context.getText(entry.text));
        }

        context.popId();
        pendingStates[column] = state.state;
        const bool dragged = followTitle(context, column, false, state);

        if (state.clicked && entry.sortable && !dragged) {
            context.playSound(Theme::Sound::Press);
            sortBy(context, column);
        }
    }

    for (const std::size_t column : columns.getOrder()) {
        const GridColumns::Column& entry = columns.get(column);
        const math::Rect2D area = columns.getColumn(context, column, titles, offset);
        const float edge = context.isRightToLeft() ? area.x : area.getRight();
        const math::Rect2D grip{edge - kHandleWidth * 0.5F, titles.y, kHandleWidth, titles.height};
        if (!entry.resizable || (!entry.pinned && (edge < body.x || edge > body.getRight()))) {
            continue;
        }

        context.pushId(entry.key);
        const Widgets::Interaction state = Widgets::drag(context, grip, 0.0F, "##resize", false);
        context.popId();
        if (state.isHovered() || state.isPressed()) {
            context.getBackend().setCursor(platform::Window::Cursor::ResizeHorizontal);
        }

        static_cast<void>(followTitle(context, column, true, state));
    }

    // The drop changes the columns, so it waits until every title drew.
    if (titleDrag && titleDrag->dropped) {
        dropTitle(context, titles);
        titleDrag.reset();
    }

    if (pendingStates != titleStates) {
        std::swap(pendingStates, titleStates);
        invalidateHighlight();
    }
}

// A title that the press holds follows the pointer, and moves its column once the drag of the press won, while the handle at its end resizes the column. The change lands once the press ended, and the result tells whether the press dragged, so it sorts nothing.
bool GridCollection::followTitle(Context& context, std::size_t column, bool resizing, const Widgets::Interaction& state) {
    const bool mine = titleDrag && titleDrag->column == column && titleDrag->resizing == resizing;
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (state.isPressed() && press) {
        if (!mine) {
            titleDrag = TitleDrag{.column = column, .resizing = resizing, .moving = false, .start = press->start.x, .current = press->position.x};
        }

        titleDrag->current = press->position.x;
        if (!resizing && columns.get(column).movable && press->won == GestureArena::Gesture::DragSource) {
            titleDrag->moving = true;
        }

        context.requestFrame();
        return false;
    }

    if (!mine) {
        return false;
    }

    const bool dragged = titleDrag->moving || (titleDrag->resizing && titleDrag->current != titleDrag->start);
    if (!dragged) {
        titleDrag.reset();
        return false;
    }

    titleDrag->dropped = true;
    return true;
}

// A resized column takes the width that the pointer reached, and a moved column the place among the columns of its group where the pointer left it. Both give the rows new types, which the collection builds from the next frame.
void GridCollection::dropTitle(Context& context, const math::Rect2D& titles) {
    const TitleDrag drag = *titleDrag;
    const std::string columnKey = columns.get(drag.column).key;
    if (drag.resizing) {
        const float moved = (drag.current - drag.start) * (context.isRightToLeft() ? -1.0F : 1.0F);
        const float width = columns.getColumn(context, drag.column, titles, getSidewaysOffset()).width + moved;
        columns.resize(drag.column, width);
        context.emit(*this, ColumnResized{.column = columnKey, .width = *columns.get(drag.column).width});
    } else {
        const std::size_t place = findDropPlace(context, titles, drag.current);
        if (place == columns.getPlace(drag.column)) {
            return;
        }

        columns.move(drag.column, place);
        matchFilters();
        context.emit(*this, ColumnMoved{.column = columnKey, .index = place + 1});
    }

    setTypes(columns.buildTypes(indents));
    invalidateLayout();
    invalidatePaint();
}

// The place of a moved column is the count of the other columns of its group whose middle lies before the pointer, from the side the UI starts.
std::size_t GridCollection::findDropPlace(Context& context, const math::Rect2D& titles, float pointer) const {
    const bool pinned = columns.get(titleDrag->column).pinned;
    std::size_t place = pinned ? 0 : columns.getPinnedCount();
    for (const std::size_t column : columns.getOrder()) {
        if (columns.get(column).pinned != pinned || column == titleDrag->column) {
            continue;
        }

        const float middle = columns.getColumn(context, column, titles, getSidewaysOffset()).getCenter().x;
        if (context.isRightToLeft() ? middle > pointer : middle < pointer) {
            ++place;
        }
    }

    return place;
}

// The edge where a moved column would land is the start of the column of its group that would follow it, or the end of the last one.
float GridCollection::findDropEdge(Context& context, const math::Rect2D& titles, std::size_t place) const {
    const bool pinned = columns.get(titleDrag->column).pinned;
    const std::size_t first = pinned ? 0 : columns.getPinnedCount();
    std::size_t counted = first;
    float edge = titles.x;
    for (const std::size_t column : columns.getOrder()) {
        if (columns.get(column).pinned != pinned || column == titleDrag->column) {
            continue;
        }

        const math::Rect2D placed = columns.getColumn(context, column, titles, getSidewaysOffset());
        if (counted == place) {
            return context.isRightToLeft() ? placed.getRight() : placed.x;
        }

        edge = context.isRightToLeft() ? placed.x : placed.getRight();
        ++counted;
    }

    return edge;
}

// A column being resized shows the line its end follows, and a title being moved the edge it would land at, across the header and the rows.
void GridCollection::paintTitleDrag(Context& context, const math::Rect2D& area) {
    if (!titleDrag->resizing && !titleDrag->moving) {
        return;
    }

    const float x = titleDrag->resizing ? titleDrag->current : findDropEdge(context, area, findDropPlace(context, area, titleDrag->current));
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Widgets::line(painter, {x, area.y}, {x, area.getBottom()}, context.getMetric(Theme::Metric::FocusWidth), context.getColor(Theme::Color::Accent));
    context.play(list);
}

// Each filter is a field over its column under the title, and the filters of the body are clipped to it and fade where they continue past it, as the titles do. A field takes the title of its column as its placeholder and its label for screen readers.
void GridCollection::drawFilters(Context& context, const math::Rect2D& band) {
    const float offset = getSidewaysOffset();
    const math::Rect2D body = columns.getBody(context, band);
    const math::Insets inset = math::Insets::uniform(context.getLength(Theme::Length::SpaceSmall) * 0.5F);
    const platform::TextInput::Options input{.keyboard = platform::TextInput::Keyboard::Search, .returnKey = platform::TextInput::ReturnKey::Search, .capitalization = platform::TextInput::Capitalization::None};
    for (const bool pinned : {true, false}) {
        DrawList& list = context.getFrameDrawList();
        Painter painter(list);
        std::optional<graphics2d::Renderer2D::Fade> fade;
        if (!pinned) {
            context.pushClip(body);
            const double shown = std::clamp(sideways.getOffset(), 0.0, sideways.getMaximum());
            fade = ScrollFade::getEdges(context, body, true, columns.getPinnedWidth() > 0.0F ? 0.0 : shown, sideways.getMaximum() - shown);
        }

        if (fade) {
            painter.pushFade(body, *fade);
        }

        for (const std::size_t column : columns.getOrder()) {
            const GridColumns::Column& entry = columns.get(column);
            if (entry.pinned != pinned || !entry.filterable) {
                continue;
            }

            Filter& filter = filters[column];
            const math::Rect2D field = columns.getColumn(context, column, band, offset).inset(inset);
            const std::string_view title = context.getText(entry.text);
            context.pushId(entry.key);
            const EditableText::Result typed = filter.field.update(context, field, {}, filter.text, {.placeholder = title, .input = input});
            context.popId();
            context.getAccessibility().addValuePart(context, typed.item, field, platform::AccessibilityElement::Role::TextField, title, filter.text, platform::AccessibilityElement::Activate);
            filter.field.paintAlone(painter, context);

            if (typed.changed) {
                context.playSound(Theme::Sound::Type);
                filterTexts[entry.key] = filter.text;
                context.emit(*this, Filtered{.column = entry.key, .text = filter.text});
            }
        }

        if (fade) {
            painter.popFade();
        }

        context.play(list);
        if (!pinned) {
            context.popClip();
        }
    }
}

// The band of the header lies behind the titles and the filters, and the edge of the pinned columns runs down the rows over their cells.
void GridCollection::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& content = paintContext.getContent();
    const math::Rect2D header = getHeader(context, content);
    const float offset = getSidewaysOffset();
    paintedHeader = header.translated(-content.getMin());
    paintedOffset = offset;
    Surfaces::drawBox(painter, context, {content.x, header.y, content.width, header.height}, getPartStyle("header"));

    const std::optional<Sort> sort = getSort();
    columns.paintTitles(painter, context, getTitles(context, header), offset, sort ? std::optional<std::size_t>(sort->column) : std::nullopt, sort && sort->descending);

    painter.drawChildren();
    const float pinned = columns.getPinnedWidth();
    if (pinned > 0.0F && pinned < header.width) {
        const float border = context.getMetric(Theme::Metric::BorderWidth);
        const math::Rect2D body = columns.getBody(context, header);
        const float edge = context.isRightToLeft() ? body.getRight() : body.x;
        Widgets::line(painter, {edge, header.getBottom()}, {edge, content.getBottom()}, border, context.getColor(Theme::Color::Border));
    }
}

void GridCollection::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    columns.paintTitleHighlight(painter, context, getTitles(context, getHeader(context, paintContext.getContent())), getSidewaysOffset(), titleStates);
}

} // namespace haylen::ui
