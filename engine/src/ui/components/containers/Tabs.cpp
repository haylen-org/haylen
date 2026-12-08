#include "ui/components/containers/Tabs.hpp"

#include <algorithm>

#include <imgui.h>

#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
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
void Tabs::arrangeContent(LayoutContext& layout, const math::Rect& bounds) {
    Component* child = getSelectedChild();
    if (child == nullptr) {
        return;
    }

    Context& context = layout.getContext();
    const float top = bounds.y + context.getMetric(Theme::Metric::ControlHeight) + context.getMetric(Theme::Metric::ItemSpacing);
    child->arrange(layout, {bounds.x, top, bounds.width, std::max(0.0F, bounds.getBottom() - top)});
}

// The child that the layout placed draws under the strip, and a tab that the person picks shows its child once the layout places it in the next frame.
void Tabs::render(Context& context, const math::Rect& bounds) {
    Component* placed = getSelectedChild();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    float x = bounds.x;
    const int chosen = getSelectedIndex();
    Widgets::line(context, {bounds.x, bounds.y + height}, {bounds.getRight(), bounds.y + height}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));

    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const math::Rect tab = context.mirror({x, bounds.y, getTabWidth(context, item), height}, bounds);
        x += tab.width;
        const bool current = static_cast<int>(index) == chosen;
        ImGui::PushID(static_cast<int>(index));
        ImGui::BeginDisabled(!item.enabled);
        const Widgets::Interaction state = Widgets::interact(context, tab, context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##tab");
        context.getAccessibility().addPart(context, ImGui::GetItemID(), tab, platform::AccessibilityElement::Role::Tab, context.getText(item.text), (current ? platform::AccessibilityElement::Selected : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));
        ImGui::EndDisabled();
        ImGui::PopID();

        const Theme::Surface surface = current ? Theme::Surface::TabSelected : Theme::Surface::Tab;
        if (context.getSurface(surface) != nullptr) {
            Surfaces::draw(context, surface, tab, math::Color::transparent());
        } else if (state.isHovered()) {
            Surfaces::fill(context, tab, context.getColor(Theme::Color::Hover), context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
        }

        if (current && context.getSurface(surface) == nullptr) {
            const float thickness = context.getMetric(Theme::Metric::FocusWidth);
            Surfaces::fill(context, {tab.x, tab.getBottom() - thickness, tab.width, thickness}, context.getColor(Theme::Color::Accent), 0.0F);
        }

        Typography::drawAligned(context, Theme::Font::Button, tab, context.getColor(current ? Theme::Color::Text : Theme::Color::TextMuted), context.getText(item.text), Alignment::Center);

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
