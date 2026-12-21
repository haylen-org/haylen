#include "ui/components/collections/List.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/DragSession.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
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
}

core::Json List::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

// A list fills the width it gets, and an unbounded width, such as the one of a horizontal scroll, gets the width of its widest row.
math::Vec2 List::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const float height = context.getMetric(Theme::Metric::ListRowHeight) * static_cast<float>(items.size());
    if (availableWidth < Constraints::kUnbounded) {
        return {availableWidth, height};
    }

    float widest = 0.0F;
    for (const ChoiceItem& item : items) {
        widest = std::max(widest, ListRow::measure(context, item));
    }

    return {widest, height};
}

// Only the rows in view, one row on each side of them and the focused row draw and register, so a long list costs what its view shows.
GestureInterest List::getGestureInterest(const PointerEvent&) const {
    return {.tap = true, .dragSource = getCommon().draggable};
}

void List::render(Context& context, const math::Rect2D& bounds) {
    if (!context.getDrag().isDragged()) {
        dragging.clear();
    }

    // The focus goes to the selected row, or to the first row that can take it.
    const bool focusing = takeFocusRequest();
    const auto target = std::ranges::find_if(items, [this](const ChoiceItem& item) { return item.id == selected && item.enabled; });
    const auto first = std::ranges::find_if(items, [](const ChoiceItem& item) { return item.enabled; });
    const auto focusedItem = target != items.end() ? target : first;
    const std::string_view focused = focusing && focusedItem != items.end() ? std::string_view(focusedItem->id) : std::string_view();
    const auto focusedIndex = focused.empty() ? items.end() : std::ranges::find(items, focused, &ChoiceItem::id);

    const float height = context.getMetric(Theme::Metric::ListRowHeight);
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
}

// The paint holds the rows the list shows, and a disabled row fades as the items of a disabled node do.
void List::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
    for (const std::size_t index : shown.getRows()) {
        const ChoiceItem& item = items[index];
        if (!item.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        ListRow::paintContent(painter, context, {bounds.x, bounds.y + height * static_cast<float>(index), bounds.width, height}, item);

        if (!item.enabled) {
            painter.popOpacity();
        }
    }
}

void List::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = context.getMetric(Theme::Metric::ListRowHeight);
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
        DrawList& list = context.getFrameDrawList();
        Painter painter(list);
        Surfaces::outline(painter, area, context.getColor(Theme::Color::Accent), context.getMetric(Theme::Metric::ControlRadius) * 0.5F, context.getMetric(Theme::Metric::FocusWidth));
        context.play(list);
    }

    DragAndDrop::drawCarried(context, row, area);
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
        context.emit(*this, Selected{.item = item.id});
    }
}

bool List::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    return true;
}

} // namespace haylen::ui
