#include "ui/components/collections/List.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/EngineTexts.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/DragAndDrop.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

void List::describe(KindBuilder<List>& builder) {
    builder.name("List").parts({"item", "icon", "label", "caption"});
    builder.event<Selected>().event<DragStarted>().event<Dropped>();
    builder.custom<&List::readItems, &List::writeItems>("items", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&List::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

void List::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
    captioned = std::ranges::any_of(items, [](const ChoiceItem& item) { return !item.caption.isEmpty(); });
}

core::Json List::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

// A list fills the width it gets, and an unbounded width, such as the one of a horizontal scroll, gets the width of its widest row. A draggable list without rows keeps the room of one, so a payload finds it.
math::Vec2 List::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const float rowHeight = ListRow::getHeight(context, captioned);
    const float emptyRoom = items.empty() && getCommon().draggable ? rowHeight : 0.0F;
    const float height = std::max(emptyRoom, rowHeight * static_cast<float>(items.size()));
    if (availableWidth < Constraints::kUnbounded) {
        return {availableWidth, height};
    }

    float widest = emptyRoom;
    for (const ChoiceItem& item : items) {
        widest = std::max(widest, ListRow::measure(context, item));
    }

    return {widest, height};
}

GestureInterest List::getGestureInterest(const PointerEvent&) const {
    return {.tap = true, .dragSource = getCommon().draggable};
}

// Only the rows in view, one row on each side of them and the focused row draw and register, so a long list costs what its view shows.
void List::render(Context& context, const math::Rect2D& bounds) {
    if (!context.getDrag().isDragged()) {
        dragging.clear();
    }

    DragAndDrop::keepCarried(context, *this, items);

    const std::string_view focused = findFocusedRow(context);
    const auto focusedIndex = focused.empty() ? items.end() : std::ranges::find(items, focused, &ChoiceItem::id);

    const float height = ListRow::getHeight(context, captioned);
    const auto [from, to] = findRowRange(context, bounds, height);
    const auto extra = focusedIndex != items.end() ? std::optional(static_cast<std::size_t>(focusedIndex - items.begin())) : remembered;
    remembered.reset();
    shown.begin();

    if (extra && *extra < items.size() && (*extra < from || *extra >= to)) {
        drawRow(context, bounds, height, *extra, focused);
    }

    for (std::size_t index = from; index < to; ++index) {
        drawRow(context, bounds, height, index, focused);
    }

    if (shown.commit()) {
        invalidatePaint();
    }

    if (const std::string_view lifted = DragAndDrop::findLeaving(context, *this); lifted != leavingRow) {
        leavingRow.assign(lifted);
        invalidatePaint();
    }

    drawEnd(context, bounds, height);
}

// The focus that the app asks for goes to the selected row, or to the first row that can take it. The focus on the end of the list goes to the last row once nothing is carried anymore, which is the row that a drop there brought.
std::string_view List::findFocusedRow(const Context& context) {
    const auto isEnabled = [](const ChoiceItem& item) { return item.enabled; };
    if (takeFocusRequest()) {
        const auto target = std::ranges::find_if(items, [this](const ChoiceItem& item) { return item.id == selected && item.enabled; });
        const auto focused = target != items.end() ? target : std::ranges::find_if(items, isEnabled);
        return focused != items.end() ? std::string_view(focused->id) : std::string_view();
    }

    if (end == 0 || context.getDrag().isCarried() || context.getFocus().getFocusedTarget() != end) {
        return {};
    }

    const auto last = std::ranges::find_if(items.rbegin(), items.rend(), isEnabled);
    return last != items.rend() ? std::string_view(last->id) : std::string_view();
}

// The paint holds the rows the list shows, where a disabled row fades as the items of a disabled node do and a row on its way to another place stays faint.
void List::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = ListRow::getHeight(context, captioned);
    for (const std::size_t index : shown.getRows()) {
        const ChoiceItem& item = items[index];
        const float shownShare = item.enabled ? 1.0F : context.getMetric(Theme::Metric::DisabledOpacity);
        const float opacity = item.id == leavingRow ? shownShare * DragAndDrop::kLeavingOpacity : shownShare;
        if (opacity < 1.0F) {
            painter.pushOpacity(opacity);
        }

        ListRow::paintContent(painter, context, {bounds.x, bounds.y + height * static_cast<float>(index), bounds.width, height}, item);

        if (opacity < 1.0F) {
            painter.popOpacity();
        }
    }
}

void List::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = ListRow::getHeight(context, captioned);
    for (const std::size_t index : shown.getRows()) {
        const math::Rect2D area{bounds.x, bounds.y + height * static_cast<float>(index), bounds.width, height};
        const std::array<float, 4> radii = ListRow::getRadii(context, area.translated(paintContext.getOffset()));
        ListRow::paintHighlight(painter, context, area, shown.getState(index), items[index].id == selected, radii);
    }
}

// The rows of the visible part of the clip of the window, in the units of the list, which the transforms drawn in the window may scale.
std::pair<std::size_t, std::size_t> List::findRowRange(const Context& context, const math::Rect2D& bounds, float height) const {
    const std::optional<math::Rect2D> clip = context.getClip();
    if (height <= 0.0F || !clip) {
        return {0, 0};
    }

    const float top = std::floor((clip->y - bounds.y) / height) - 1.0F;
    const float bottom = std::ceil((clip->getBottom() - bounds.y) / height) + 1.0F;
    const auto limit = static_cast<float>(items.size());
    return {static_cast<std::size_t>(std::clamp(top, 0.0F, limit)), static_cast<std::size_t>(std::clamp(bottom, 0.0F, limit))};
}

// Accept on a row of a draggable list chooses it first, and accept on the chosen row picks it up, so the keyboard, gamepads and remotes both choose rows and carry them.
void List::drawRow(Context& context, const math::Rect2D& bounds, float height, std::size_t index, std::string_view focused) {
    const ChoiceItem& item = items[index];
    const math::Rect2D area{bounds.x, bounds.y + height * static_cast<float>(index), bounds.width, height};
    context.pushId(item.id.c_str());
    context.beginDisabled(!item.enabled);
    const Widgets::Interaction state = ListRow::interact(context, area);
    shown.show(index, state);
    context.nameItem(item.id, area);
    const ItemStack::Id row = state.id;
    context.getAccessibility().addPart(context, row, area, platform::AccessibilityElement::Role::Button, context.getText(item.text), (item.id == selected ? platform::AccessibilityElement::Selected : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));
    const bool activated = context.getFocus().isActivated(row);
    const bool draggable = getCommon().draggable;
    const bool choosing = draggable && activated && item.id != selected && !context.getDrag().isCarried();

    if (item.id == focused) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (context.getFocus().getFocusedTarget() == row) {
        remembered = index;
    }

    const bool moves = draggable || !getCommon().accepts.empty();
    const DragAndDrop::Result moved = moves ? DragAndDrop::handle(context, *this, item.id, item.image, state.id, area, !choosing) : DragAndDrop::Result{};
    if (moved.hovering) {
        DragAndDrop::drawMark(context, area, context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
    }

    DragAndDrop::drawCarried(context, row, area);
    if (moved.lifted) {
        drawLifted(context, area.translated(*moved.lifted), item);
    }

    context.endDisabled();
    context.popId();

    if (moved.dragged && dragging != item.id) {
        dragging = item.id;
        context.emit(*this, DragStarted{.item = item.id});
    }

    if (moved.picked) {
        context.emit(*this, DragStarted{.item = item.id});
    } else if (moved.dropped) {
        context.emit(*this, Dropped{.item = item.id, .source = moved.dropped->first, .sourceItem = moved.dropped->second});
    } else if (state.clicked && (!draggable || !activated || choosing)) {
        selected = item.id;
        invalidatePaint();
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = item.id, .clicks = state.clicks});
    }
}

void List::drawLifted(Context& context, const math::Rect2D& area, const ChoiceItem& item) {
    context.beginDragLayer();
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    DragAndDrop::paintLifted(painter, context, area, context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
    ListRow::paintContent(painter, context, area, item);
    context.play(list);
    context.endDragLayer();
}

// The room is a stop of the focus only while the focus carries a payload that the list takes, and room under one unit is what the layout rounds the height of the rows by.
void List::drawEnd(Context& context, const math::Rect2D& bounds, float height) {
    end = 0;
    const float top = bounds.y + height * static_cast<float>(items.size());
    const math::Rect2D room{bounds.x, top, bounds.width, bounds.getBottom() - top};
    const DragSession& drag = context.getDrag();
    if (room.height < 1.0F || !drag.isAcceptedBy(getCommon().accepts)) {
        return;
    }

    const float radius = context.getMetric(Theme::Metric::ControlRadius) * 0.5F;
    if (drag.isCarried()) {
        end = Widgets::interact(context, room, radius, "##end").id;
        context.getAccessibility().addPart(context, end, room, platform::AccessibilityElement::Role::Button, context.getText(EngineTexts::Id::ListEnd), 0);
    }

    const DragAndDrop::Result moved = DragAndDrop::receive(context, *this, end, room);
    if (moved.hovering) {
        DragAndDrop::drawMark(context, room, radius);
    }

    DragAndDrop::drawCarried(context, end, room);
    if (moved.dropped) {
        context.emit(*this, Dropped{.item = std::nullopt, .source = moved.dropped->first, .sourceItem = moved.dropped->second});
    }
}

bool List::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    return true;
}

} // namespace haylen::ui
