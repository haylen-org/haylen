#include "ui/components/containers/Tabs.hpp"

#include <algorithm>

#include <imgui.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

void Tabs::describe(KindBuilder<Tabs>& builder) {
    builder.name("Tabs").parts({"tab", "indicator"}).event<Selected>();
    builder.custom<&Tabs::readItems, &Tabs::writeItems>("items", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility});
    builder.property<&Tabs::selected>("selected", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

void Tabs::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json Tabs::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

math::Vec2 Tabs::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    float strip = 0.0F;
    for (const ChoiceItem& item : items) {
        strip += getTabWidth(context, item);
    }

    math::Vec2 content;
    if (Component* child = getSelectedChild()) {
        content = child->measure(layout, Constraints::forWidth(constraints.getAvailableWidth()));
    }

    return {std::max(strip, content.x), context.getMetric(Theme::Metric::ControlHeight) + context.getMetric(Theme::Metric::ItemSpacing) + content.y};
}

// The child of the selected tab lies under the strip of tabs.
void Tabs::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    Component* child = getSelectedChild();
    if (child == nullptr) {
        return;
    }

    Context& context = layout.getContext();
    const float top = bounds.y + context.getMetric(Theme::Metric::ControlHeight) + context.getMetric(Theme::Metric::ItemSpacing);
    child->arrange(layout, {bounds.x, top, bounds.width, std::max(0.0F, bounds.getBottom() - top)});
}

// The child that the layout placed draws under the strip, and a tab that the person picks shows its child once the layout places it in the next frame.
void Tabs::render(Context& context, const math::Rect2D& bounds) {
    Component* placed = getSelectedChild();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    float x = bounds.x;
    const int chosen = getSelectedIndex();
    hoveredTab = -1;

    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const math::Rect2D tab = context.mirror({x, bounds.y, getTabWidth(context, item), height}, bounds);
        x += tab.width;
        const bool current = static_cast<int>(index) == chosen;
        context.pushId(static_cast<int>(index));
        context.beginDisabled(!item.enabled);
        const Widgets::Interaction state = Widgets::interact(context, tab, context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##tab");
        context.getAccessibility().addPart(context, state.id, tab, platform::AccessibilityElement::Role::Tab, context.getText(item.text), (current ? platform::AccessibilityElement::Selected : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));
        context.endDisabled();
        context.popId();

        if (state.isHovered()) {
            hoveredTab = static_cast<int>(index);
        }

        if (state.clicked && !current) {
            selected = item.id;
            invalidateLayout();
            context.playSound(Theme::Sound::Press);
            context.emit(*this, Selected{.item = item.id});
        }
    }

    if (placed != nullptr) {
        placed->draw(context);
    }
}

math::Rect2D Tabs::getTab(Context& context, const math::Rect2D& bounds, std::size_t index) const {
    float x = bounds.x;
    for (std::size_t before = 0; before < index; ++before) {
        x += getTabWidth(context, items[before]);
    }

    return context.mirror({x, bounds.y, getTabWidth(context, items[index]), context.getMetric(Theme::Metric::ControlHeight)}, bounds);
}

void Tabs::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    const int chosen = getSelectedIndex();
    Widgets::line(painter, {bounds.x, bounds.y + height}, {bounds.getRight(), bounds.y + height}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));

    for (std::size_t index = 0; index < items.size(); ++index) {
        const math::Rect2D tab = getTab(context, bounds, index);
        const bool current = static_cast<int>(index) == chosen;
        const Theme::Surface surface = current ? Theme::Surface::TabSelected : Theme::Surface::Tab;
        if (context.getSurface(surface) != nullptr) {
            Surfaces::draw(painter, context, surface, tab, math::Color::transparent());
        } else if (current) {
            const float thickness = context.getMetric(Theme::Metric::FocusWidth);
            Surfaces::fill(painter, {tab.x, tab.getBottom() - thickness, tab.width, thickness}, context.getColor(Theme::Color::Accent), 0.0F);
        }

        Typography::drawAligned(painter, context, Theme::Font::Button, tab, context.getColor(current ? Theme::Color::Text : Theme::Color::TextMuted), context.getText(items[index].text), Alignment::Center);
    }
}

// The tab under the pointer lights unless the theme paints its tabs with images.
void Tabs::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (hoveredTab < 0 || static_cast<std::size_t>(hoveredTab) >= items.size()) {
        return;
    }

    Context& context = paintContext.getContext();
    const auto index = static_cast<std::size_t>(hoveredTab);
    const Theme::Surface surface = static_cast<int>(index) == getSelectedIndex() ? Theme::Surface::TabSelected : Theme::Surface::Tab;
    if (context.getSurface(surface) == nullptr) {
        Surfaces::fill(painter, getTab(context, paintContext.getContent(), index), context.getColor(Theme::Color::Hover), context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
    }
}

float Tabs::getTabWidth(Context& context, const ChoiceItem& item) const {
    return Typography::measure(context, Theme::Font::Button, context.getText(item.text)).x + context.getMetric(Theme::Metric::TabPaddingX) * 2.0F;
}

int Tabs::getSelectedIndex() const {
    const int index = ChoiceItem::indexOf(items, selected);
    return index >= 0 || items.empty() ? index : 0;
}

// A child outside the flow, such as an anchored one, lies where the node places it, so the tabs leave it alone.
Component* Tabs::getSelectedChild() const {
    const int index = getSelectedIndex();
    if (index < 0 || static_cast<std::size_t>(index) >= getChildren().size()) {
        return nullptr;
    }

    Component* child = getChildren()[static_cast<std::size_t>(index)].get();
    return child->isDetached() ? nullptr : child;
}

bool Tabs::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::TabList;
    return true;
}

} // namespace haylen::ui
