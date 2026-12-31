#include "ui/components/containers/Accordion.hpp"

#include <algorithm>
#include <array>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/collections/ListRow.hpp"

namespace haylen::ui {

void Accordion::describe(KindBuilder<Accordion>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Accordion").parts({"header", "arrow", "label"}).event<Toggled>();
    builder.custom<&Accordion::readItems, &Accordion::writeItems>("items", {.invalidation = measured});
    builder.property<&Accordion::multiple>("multiple", {.invalidation = Invalidation::kAccessibility, .flags = {.inspect = true}});
    builder.custom<&Accordion::readExpanded, &Accordion::writeExpanded>("expanded", {.invalidation = measured, .player = true});
}

void Accordion::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json Accordion::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

void Accordion::readExpanded(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* listed = reader.take(name, what);
    if (listed == nullptr) {
        return;
    }

    expandedGiven = true;
    if (!PropertyReader::isList(*listed) || !std::ranges::all_of(*listed, [](const core::Json& entry) { return entry.is_string(); })) {
        reader.fail(name, "must be a list of item ids");
    }

    expanded.clear();
    for (const core::Json& entry : *listed) {
        expanded.insert(entry.get<std::string>());
    }
}

core::Json Accordion::writeExpanded(std::string_view) const {
    core::Json listed = core::Json::array();
    for (const std::string& item : expanded) {
        listed.push_back(item);
    }

    return listed;
}

// An accordion fills the width it gets, and an unbounded width, such as the one of a horizontal scroll, gets the width of its widest header or open section.
math::Vec2 Accordion::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float availableWidth = constraints.getAvailableWidth();
    const float header = context.getMetric(Theme::Metric::ControlHeight);
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    const float arrow = context.getMetric(Theme::Metric::IconSize);
    math::Vec2 size{0.0F, header * static_cast<float>(items.size())};
    for (std::size_t index = 0; index < items.size(); ++index) {
        size.x = std::max(size.x, Typography::measure(context, Theme::Font::Button, context.getText(items[index].text)).x + arrow + context.getMetric(Theme::Metric::RowPadding) * 3.0F);
        Component* section = getSection(index);
        if (section != nullptr && expanded.contains(items[index].id)) {
            const math::Vec2 measured = section->measure(layout, Constraints::forWidth(availableWidth));
            size = {std::max(size.x, measured.x), size.y + measured.y + spacing * 2.0F};
        }
    }

    return {availableWidth < Constraints::kUnbounded ? availableWidth : size.x, size.y};
}

// Each open section lies under its header with the spacing of the theme above and below it.
void Accordion::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Context& context = layout.getContext();
    const float header = context.getMetric(Theme::Metric::ControlHeight);
    const float spacing = context.getMetric(Theme::Metric::ItemSpacing);
    rows.clear();
    float y = bounds.y;
    for (std::size_t index = 0; index < items.size(); ++index) {
        rows.push_back({.top = y - bounds.y, .open = false});
        y += header;

        Component* section = getSection(index);
        if (section == nullptr || !expanded.contains(items[index].id)) {
            continue;
        }

        const float height = section->measure(layout, Constraints::forWidth(bounds.width)).y;
        section->arrange(layout, {bounds.x, y + spacing, bounds.width, height});
        rows.back().open = true;
        y += height + spacing * 2.0F;
    }
}

// The headers and sections draw where the layout placed them, and a section that the person opens shows once the layout places it in the next frame, while one that closes draws until the layout takes its room away, so no frame shows an empty place.
void Accordion::render(Context& context, const math::Rect2D& bounds) {
    const float header = context.getMetric(Theme::Metric::ControlHeight);
    // The focus goes to the first item that can open.
    const auto first = std::ranges::find_if(items, [](const ChoiceItem& item) { return item.enabled; });
    const std::string focused = takeFocusRequest() && first != items.end() ? first->id : std::string();
    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const bool open = expanded.contains(item.id);
        const math::Rect2D row{bounds.x, bounds.y + rows[index].top, bounds.width, header};

        context.pushId(item.id.c_str());
        context.beginDisabled(!item.enabled);
        const Widgets::Interaction state = ListRow::interact(context, row);
        context.getAccessibility().addPart(context, state.id, row, platform::AccessibilityElement::Role::Button, context.getText(item.text), (open ? platform::AccessibilityElement::Expanded : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));

        if (item.id == focused) {
            Widgets::focusItem(context, state.id, state.bounds);
        }

        context.endDisabled();
        context.popId();

        // The background of a row rounds with the surfaces around it, which lie in UI coordinates, so the row keeps its corners for its highlight.
        const std::array<float, 4> radii = ListRow::getRadii(context, row);
        if (radii != rows[index].radii) {
            rows[index].radii = radii;
            invalidateHighlight();
        }

        rows[index].state = state.state;

        if (state.clicked) {
            toggle(context, item);
        }

        Component* section = getSection(index);
        if (section != nullptr && rows[index].open) {
            section->draw(context);
        }
    }
}

// Each header paints its arrow, its label and the line under it, faded while its item is disabled.
void Accordion::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float header = context.getMetric(Theme::Metric::ControlHeight);
    const float arrow = context.getMetric(Theme::Metric::IconSize);
    const float padding = context.getMetric(Theme::Metric::RowPadding);
    for (std::size_t index = 0; index < items.size() && index < rows.size(); ++index) {
        const ChoiceItem& item = items[index];
        const bool open = expanded.contains(item.id);
        const math::Rect2D row{bounds.x, bounds.y + rows[index].top, bounds.width, header};
        if (!item.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        Widgets::arrow(painter, context, context.mirror({row.x + padding, row.y, arrow, row.height}, row).getCenter(), arrow * 0.4F, Widgets::mirror(context, open ? FocusDirection::Down : FocusDirection::Right), context.getColor(Theme::Color::TextMuted));
        Typography::drawAligned(painter, context, Theme::Font::Button, context.mirror(math::Rect2D::fromMinMax({row.x + padding * 2.0F + arrow, row.y}, row.getMax()), row), context.getColor(Theme::Color::Text), context.getText(item.text), Alignment::Start);

        if (!item.enabled) {
            painter.popOpacity();
        }

        Widgets::line(painter, {row.x, row.getBottom()}, {row.getRight(), row.getBottom()}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));
    }
}

void Accordion::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float header = context.getMetric(Theme::Metric::ControlHeight);
    for (const Row& row : rows) {
        ListRow::paintHighlight(painter, context, {bounds.x, bounds.y + row.top, bounds.width, header}, row.state, false, row.radii);
    }
}

// A child outside the flow, such as an anchored one, lies where the node places it, so it is no section.
Component* Accordion::getSection(std::size_t index) const {
    if (index >= getChildren().size()) {
        return nullptr;
    }

    Component* child = getChildren()[index].get();
    return child->getCommon().visible && !child->isDetached() ? child : nullptr;
}

// A section that opens alone closes the others, and each of them reports its toggle first.
void Accordion::toggle(Context& context, const ChoiceItem& item) {
    const bool open = !expanded.contains(item.id);
    context.playSound(Theme::Sound::Press);

    if (!open) {
        expanded.erase(item.id);
    } else {
        if (!multiple) {
            for (const ChoiceItem& other : items) {
                if (expanded.contains(other.id)) {
                    context.emit(*this, Toggled{.item = other.id, .expanded = false});
                }
            }

            expanded.clear();
        }

        expanded.insert(item.id);
    }

    invalidateLayout();
    context.emit(*this, Toggled{.item = item.id, .expanded = open});
}

// The open items of the node that this one replaced stay open unless the app named the open items of this one.
void Accordion::restoreKeptState(const NodeStateStore::State& state) {
    if (state.expanded && !expandedGiven) {
        expanded = *state.expanded;
    }
}

} // namespace haylen::ui
