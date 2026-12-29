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
    const float height = measureHeight(context, items);
    const float availableWidth = constraints.getAvailableWidth();
    return {availableWidth < Constraints::kUnbounded ? availableWidth : measureWidth(context, items, 0), height};
}

// The focus goes to the selected item when it shows and can take it, or to the first item that can.
void Tree::render(Context& context, const math::Rect2D& bounds) {
    pressedDirection = takeFocusDirection(context);
    focused.clear();
    if (takeFocusRequest()) {
        const ChoiceItem* target = findShown(items, selected);
        target = target != nullptr ? target : findShown(items, {});
        focused = target != nullptr ? target->id : std::string();
    }

    float y = bounds.y;
    std::size_t row = 0;
    shown.begin();
    drawItems(context, bounds, items, 0, y, row);
}

void Tree::paint(PaintContext& paintContext, Painter& painter) {
    float y = paintContext.getContent().y;
    std::size_t row = 0;
    paintItems(paintContext, painter, items, 0, y, row, false);
}

void Tree::paintHighlight(PaintContext& paintContext, Painter& painter) {
    float y = paintContext.getContent().y;
    std::size_t row = 0;
    paintItems(paintContext, painter, items, 0, y, row, true);
}

// The rows paint as they draw, with the arrow of an item that holds others and the content of each row, or with the background of each row for the highlight, and a disabled row fades as the items of a disabled node do.
void Tree::paintItems(PaintContext& paintContext, Painter& painter, const std::vector<ChoiceItem>& branch, int depth, float& y, std::size_t& row, bool highlight) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float indent = context.getMetric(Theme::Metric::IconSize);
    for (const ChoiceItem& item : branch) {
        const float height = ListRow::getHeight(context, !item.caption.isEmpty());
        const math::Rect2D area{bounds.x, y, bounds.width, height};
        const float left = bounds.x + indent * static_cast<float>(depth);
        const bool open = expanded.contains(item.id);
        const std::size_t index = row;
        y += height;
        ++row;

        if (!item.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        if (highlight) {
            const std::array<float, 4> radii = ListRow::getRadii(context, area.translated(paintContext.getOffset()));
            ListRow::paintHighlight(painter, context, area, shown.getState(index), item.id == selected, radii);
        } else {
            if (!item.children.empty()) {
                const math::Rect2D arrow = context.mirror({left, area.y, indent, height}, area);
                Widgets::arrow(painter, context, arrow.getCenter(), indent * 0.4F, Widgets::mirror(context, open ? FocusDirection::Down : FocusDirection::Right), context.getColor(Theme::Color::TextMuted));
            }

            ListRow::paintContent(painter, context, context.mirror(math::Rect2D::fromMinMax({left + indent - context.getMetric(Theme::Metric::RowPadding), area.y}, area.getMax()), area), item);
        }

        if (!item.enabled) {
            painter.popOpacity();
        }

        if (open) {
            paintItems(paintContext, painter, item.children, depth + 1, y, row, highlight);
        }
    }
}

float Tree::measureWidth(Context& context, const std::vector<ChoiceItem>& branch, int depth) const {
    const float indent = context.getMetric(Theme::Metric::IconSize);
    float widest = 0.0F;
    for (const ChoiceItem& item : branch) {
        widest = std::max(widest, indent * static_cast<float>(depth + 1) - context.getMetric(Theme::Metric::RowPadding) + ListRow::measure(context, item));
        if (expanded.contains(item.id)) {
            widest = std::max(widest, measureWidth(context, item.children, depth + 1));
        }
    }

    return widest;
}

const ChoiceItem* Tree::findShown(const std::vector<ChoiceItem>& branch, std::string_view wanted) const {
    for (const ChoiceItem& item : branch) {
        if (item.enabled && (wanted.empty() || item.id == wanted)) {
            return &item;
        }

        if (expanded.contains(item.id)) {
            if (const ChoiceItem* found = findShown(item.children, wanted)) {
                return found;
            }
        }
    }

    return nullptr;
}

float Tree::measureHeight(Context& context, const std::vector<ChoiceItem>& branch) const {
    float height = 0.0F;
    for (const ChoiceItem& item : branch) {
        height += ListRow::getHeight(context, !item.caption.isEmpty());
        if (expanded.contains(item.id)) {
            height += measureHeight(context, item.children);
        }
    }

    return height;
}

void Tree::drawItems(Context& context, const math::Rect2D& bounds, const std::vector<ChoiceItem>& branch, int depth, float& y, std::size_t& row) {
    const float indent = context.getMetric(Theme::Metric::IconSize);
    for (const ChoiceItem& item : branch) {
        const float height = ListRow::getHeight(context, !item.caption.isEmpty());
        const math::Rect2D area{bounds.x, y, bounds.width, height};
        const float left = bounds.x + indent * static_cast<float>(depth);
        const bool open = expanded.contains(item.id);
        const std::size_t index = row;
        y += height;
        ++row;

        context.pushId(item.id.c_str());
        context.beginDisabled(!item.enabled);

        // The arrow lies above the row, so it takes the pointer over it, and only the row takes the focus, where left and right close and open the item.
        const Widgets::Interaction state = ListRow::interact(context, area);
        const math::Rect2D arrow = context.mirror({left, area.y, indent, height}, area);
        bool toggled = !item.children.empty() && Widgets::interact(context, arrow, context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##toggle", false).clicked;
        shown.show(index, state);
        addPart(context, state.id, item, area, open);
        context.nameItem(item.id, area);

        if (item.id == focused) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        if (pressedDirection && state.id == context.getFocus().getFocusedTarget() && !item.children.empty() && open == (Widgets::getStep(context, *pressedDirection) < 0)) {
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

        if (open && !toggled) {
            drawItems(context, bounds, item.children, depth + 1, y, row);
        }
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
    }
}

} // namespace haylen::ui
