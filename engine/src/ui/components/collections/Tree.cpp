#include "ui/components/collections/Tree.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/ItemStack.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

void Tree::describe(KindBuilder<Tree>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Tree").parts({"item", "arrow", "icon", "label", "caption"});
    builder.event<Selected>().event<Toggled>();
    builder.custom<&Tree::readItems, &Tree::writeItems>("items", {.invalidation = measured});
    builder.property<&Tree::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
    builder.custom<&Tree::readExpanded, &Tree::writeExpanded>("expanded", {.invalidation = measured, .player = true});
}

void Tree::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    rows.clear();
    rowsListed = false;
    ChoiceItem::readList(reader, name, what, items, true);
}

core::Json Tree::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

void Tree::readExpanded(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    expandedGiven = true;
    if (!PropertyReader::isList(*listed) || !std::ranges::all_of(*listed, &core::Json::is_string)) {
        reader.fail(name, "must be a list of item ids");
    }

    rowsListed = false;
    expanded.clear();
    for (const core::Json& entry : *listed) {
        expanded.insert(entry.get<std::string>());
    }
}

core::Json Tree::writeExpanded(std::string_view) const {
    core::Json ids = core::Json::array();
    for (const std::string& item : expanded) {
        ids.push_back(item);
    }

    return ids;
}

// A tree fills the width it gets, and an unbounded width, such as the one of a horizontal scroll, gets the width of its widest row that shows.
math::Vec2 Tree::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    listRows(context);
    const float height = rows.empty() ? 0.0F : rows.back().top + rows.back().height;
    const float availableWidth = constraints.getAvailableWidth();
    return {availableWidth < Constraints::kUnbounded ? availableWidth : measureWidth(context), height};
}

void Tree::listRows(Context& context) {
    const float plain = ListRow::getHeight(context, false);
    const float captioned = ListRow::getHeight(context, true);
    if (rowsListed && plain == rowHeight && captioned == captionedHeight) {
        return;
    }

    rowsListed = true;
    rowHeight = plain;
    captionedHeight = captioned;
    rows.clear();
    float top = 0.0F;
    listBranch(items, 0, top);
}

void Tree::listBranch(const std::vector<ChoiceItem>& branch, int depth, float& top) {
    for (const ChoiceItem& item : branch) {
        const float height = item.caption.isEmpty() ? rowHeight : captionedHeight;
        const bool open = expanded.contains(item.id);
        rows.push_back({.item = &item, .depth = depth, .top = top, .height = height, .open = open});
        top += height;
        if (open) {
            listBranch(item.children, depth + 1, top);
        }
    }
}

// The focus goes to the selected item when it shows and can take it, or to the first item that can.
void Tree::render(Context& context, const math::Rect2D& bounds) {
    listRows(context);
    pressedDirection = takeFocusDirection(context);
    requested.reset();
    if (takeFocusRequest()) {
        requested = findRow(selected);
        requested = requested ? requested : findRow({});
    }

    const RowWindow::Reach reach = RowWindow::getReach(context);
    const auto first = std::ranges::partition_point(rows, [&](const Row& row) { return bounds.y + row.top + row.height <= reach.top; });
    const auto last = std::ranges::partition_point(rows, [&](const Row& row) { return bounds.y + row.top < reach.bottom; });
    const std::optional<std::size_t> held = window.findFocused(rows.size(), [this](std::size_t index) -> std::string_view { return rows[index].item->id; });
    window.choose(static_cast<std::size_t>(first - rows.begin()), static_cast<std::size_t>(last - rows.begin()), rows.size(), {held, requested});

    shown.begin();
    window.begin();
    for (const std::size_t index : window.getRows()) {
        drawRow(context, bounds, index);
    }

    window.end();
    if (shown.commit()) {
        invalidatePaint();
    }
}

void Tree::paint(PaintContext& paintContext, Painter& painter) {
    paintRows(paintContext, painter, false);
}

void Tree::paintHighlight(PaintContext& paintContext, Painter& painter) {
    paintRows(paintContext, painter, true);
}

// The rows in view paint as they draw, with the arrow of an item that holds others and the content of each row, or with the background of each row for the highlight, and a disabled row fades as the items of a disabled node do.
void Tree::paintRows(PaintContext& paintContext, Painter& painter, bool highlight) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float indent = context.getMetric(Theme::Metric::IconSize);
    for (const std::size_t index : shown.getRows()) {
        const Row& row = rows[index];
        const ChoiceItem& item = *row.item;
        const math::Rect2D area{bounds.x, bounds.y + row.top, bounds.width, row.height};
        const float left = bounds.x + indent * static_cast<float>(row.depth);
        if (!item.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        if (highlight) {
            const std::array<float, 4> radii = ListRow::getRadii(context, area.translated(paintContext.getOffset()));
            ListRow::paintHighlight(painter, context, area, shown.getState(index), item.id == selected, radii);
        } else {
            if (!item.children.empty()) {
                const math::Rect2D arrow = context.mirror({left, area.y, indent, row.height}, area);
                Widgets::arrow(painter, context, arrow.getCenter(), indent * 0.4F, Widgets::mirror(context, row.open ? FocusDirection::Down : FocusDirection::Right), context.getColor(Theme::Color::TextMuted));
            }

            ListRow::paintContent(painter, context, context.mirror(math::Rect2D::fromMinMax({left + indent - context.getMetric(Theme::Metric::RowPadding), area.y}, area.getMax()), area), item);
        }

        if (!item.enabled) {
            painter.popOpacity();
        }
    }
}

float Tree::measureWidth(Context& context) const {
    const float indent = context.getMetric(Theme::Metric::IconSize);
    const float padding = context.getMetric(Theme::Metric::RowPadding);
    float widest = 0.0F;
    for (const Row& row : rows) {
        widest = std::max(widest, indent * static_cast<float>(row.depth + 1) - padding + ListRow::measure(context, *row.item));
    }

    return widest;
}

std::optional<std::size_t> Tree::findRow(std::string_view wanted) const {
    const auto found = std::ranges::find_if(rows, [wanted](const Row& row) { return row.item->enabled && (wanted.empty() || row.item->id == wanted); });
    return found != rows.end() ? std::optional(static_cast<std::size_t>(found - rows.begin())) : std::nullopt;
}

void Tree::drawRow(Context& context, const math::Rect2D& bounds, std::size_t index) {
    const Row row = rows[index];
    const ChoiceItem& item = *row.item;
    const float indent = context.getMetric(Theme::Metric::IconSize);
    const math::Rect2D area{bounds.x, bounds.y + row.top, bounds.width, row.height};
    const float left = bounds.x + indent * static_cast<float>(row.depth);
    context.pushId(item.id.c_str());
    context.beginDisabled(!item.enabled);

    // The arrow lies above the row, so it takes the pointer over it, and only the row takes the focus, where left and right close and open the item.
    const Widgets::Interaction state = ListRow::interact(context, area);
    const math::Rect2D arrow = context.mirror({left, area.y, indent, row.height}, area);
    bool toggled = !item.children.empty() && Widgets::interact(context, arrow, context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##toggle", false).clicked;
    addPart(context, state.id, item, area, row.open);
    context.nameItem(item.id, area);
    window.note(context, state.id, index, item.id);
    if (Widgets::isVisible(context, area)) {
        shown.show(index, state);
    }

    if (index == requested) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (pressedDirection && state.id == context.getFocus().getFocusedTarget() && !item.children.empty() && row.open == (Widgets::getStep(context, *pressedDirection) < 0)) {
        toggled = true;
        pressedDirection.reset();
    }

    context.endDisabled();
    context.popId();

    if (toggled) {
        toggle(context, item);
    } else if (state.clicked) {
        selected = item.id;
        invalidatePaint();
        context.playSound(Theme::Sound::Press);
        context.emit(*this, Selected{.item = item.id, .clicks = state.clicks});
    }
}

// The rows of an item that opens or closes show or hide, so the tree takes another height.
void Tree::toggle(Context& context, const ChoiceItem& item) {
    const bool open = !expanded.contains(item.id);
    if (open) {
        expanded.insert(item.id);
    } else {
        expanded.erase(item.id);
    }

    rowsListed = false;
    invalidateLayout();
    context.playSound(Theme::Sound::Press);
    context.emit(*this, Toggled{.item = item.id, .expanded = open});
}

// Every row reads as an element of the tree, with its text and whether it is selected, open and disabled.
void Tree::addPart(Context& context, ItemStack::Id row, const ChoiceItem& item, const math::Rect2D& area, bool open) const {
    std::uint8_t states = item.id == selected ? platform::AccessibilityElement::Selected : 0;
    if (!item.enabled) {
        states |= platform::AccessibilityElement::Disabled;
    }

    if (open) {
        states |= platform::AccessibilityElement::Expanded;
    }

    context.getAccessibility().addPart(context, row, area, platform::AccessibilityElement::Role::Button, context.getText(item.text), states);
}

bool Tree::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::List;
    return true;
}

// The open items of the node that this one replaced stay open unless the app named the open items of this one.
void Tree::restoreKeptState(const NodeStateStore::State& state) {
    if (state.expanded && !expandedGiven) {
        expanded = *state.expanded;
        rowsListed = false;
    }
}

} // namespace haylen::ui
