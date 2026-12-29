#include "ui/components/containers/Tabs.hpp"

#include <algorithm>
#include <utility>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"
#include "ui/components/ChoiceItem.hpp"

namespace haylen::ui {

void Tabs::describe(KindBuilder<Tabs>& builder) {
    builder.name("Tabs").parts({"tab", "indicator"}).event<Changed>();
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

    return {std::max(std::min(strip, constraints.getAvailableWidth()), content.x), context.getMetric(Theme::Metric::ControlHeight) + context.getMetric(Theme::Metric::ItemSpacing) + content.y};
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

GestureInterest Tabs::getGestureInterest(const PointerEvent& down) const {
    GestureInterest interest = Component::getGestureInterest(down);
    interest.scrollsHorizontally = scroll.getMaximum() > 0.0 && drawnStrip.contains(down.position);
    interest.gliding = interest.scrollsHorizontally && scroll.isGliding();
    return interest;
}

// The child that the layout placed draws under the strip, and a tab that the person picks shows its child once the layout places it in the next frame.
void Tabs::render(Context& context, const math::Rect2D& bounds) {
    Component* placed = getSelectedChild();
    const math::Rect2D strip = getStrip(context, bounds);
    followStrip(context, strip);

    // Only a strip that scrolls clips its tabs, and a tab that takes the focus comes into view from where it drew.
    const bool scrolls = scroll.getMaximum() > 0.0;
    if (scrolls) {
        context.pushClip(strip);
    }

    FocusNavigator& focus = context.getFocus();
    const std::size_t firstTarget = focus.getTargetCount();
    const int chosen = getSelectedIndex();
    float x = strip.x;
    hoveredTab = -1;

    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const math::Rect2D tab = getTab(context, strip, x, getTabWidth(context, item));
        x += tab.width;
        const bool current = static_cast<int>(index) == chosen;
        context.pushId(static_cast<int>(index));
        context.beginDisabled(!item.enabled);
        const Widgets::Interaction state = Widgets::interact(context, tab, context.getMetric(Theme::Metric::ControlRadius) * 0.5F, "##tab");
        context.getAccessibility().addPart(context, state.id, tab, platform::AccessibilityElement::Role::Tab, context.getText(item.text), (current ? platform::AccessibilityElement::Selected : 0) | (item.enabled ? 0 : platform::AccessibilityElement::Disabled));
        context.nameItem(item.id, tab);
        context.endDisabled();
        context.popId();

        if (state.isHovered()) {
            hoveredTab = static_cast<int>(index);
        }

        if (state.clicked && !current) {
            selected = item.id;
            invalidateLayout();
            context.playSound(Theme::Sound::Press);
            context.emit(*this, Changed{.selected = item.id});
        }
    }

    if (scrolls) {
        context.popClip();
        const bool mirrored = context.isRightToLeft();
        const double maximum = scroll.getMaximum();
        const double position = mirrored ? maximum - scroll.getOffset() : scroll.getOffset();
        if (const std::optional<double> target = focus.revealIn(firstTarget, strip, true, position, maximum, ScrollFade::getLength(context, strip, true))) {
            scroll.moveTo(context, mirrored ? maximum - *target : *target);
            revealingFocus = true;
        }

        // The tab that the strip glides to counts as shown before it arrives, so a direction pressed meanwhile moves on from it.
        revealingFocus = revealingFocus && scroll.isGliding() && !scroll.isDragging();
        if (revealingFocus) {
            focus.markShownSince(firstTarget);
        }
    }

    if (placed != nullptr) {
        placed->draw(context);
    }
}

math::Rect2D Tabs::getStrip(Context& context, const math::Rect2D& bounds) {
    return {bounds.x, bounds.y, bounds.width, context.getMetric(Theme::Metric::ControlHeight)};
}

math::Rect2D Tabs::getTab(Context& context, const math::Rect2D& strip, float x, float width) const {
    return context.mirror({x - offset, strip.y, width, strip.height}, strip);
}

// The strip follows the wheel, the trackpad and the finger while its tabs are longer than it.
void Tabs::followStrip(Context& context, const math::Rect2D& strip) {
    float length = 0.0F;
    for (const ChoiceItem& item : items) {
        length += getTabWidth(context, item);
    }

    drawnStrip = strip;
    const float overflow = length - strip.width;
    scroll.setRange(overflow >= kFitSlack ? overflow : 0.0F, strip.width);
    revealSelected(context, strip);
    scroll.follow(context, context.getId("##strip"), strip, std::nullopt);

    const LayoutContext layout(context);
    const float shown = layout.roundX(static_cast<float>(scroll.getOffset()));
    if (shown != offset) {
        offset = shown;
        invalidatePaint();
    }
}

// A strip that appears or takes another width shows the selected tab at once, and a tab that is selected afterwards glides into view, while a strip that the person scrolled away from its tab stays there.
void Tabs::revealSelected(Context& context, const math::Rect2D& strip) {
    const int chosen = getSelectedIndex();
    if (chosen < 0) {
        return;
    }

    const auto selectedIndex = static_cast<std::size_t>(chosen);
    const std::optional<double> restored = std::exchange(restoredOffset, std::nullopt);
    const bool resized = revealedWidth != strip.width;
    if (!resized && revealed == items[selectedIndex].id) {
        return;
    }

    revealed = items[selectedIndex].id;
    revealedWidth = strip.width;
    if (restored) {
        scroll.jumpTo(*restored);
        return;
    }

    float start = 0.0F;
    for (std::size_t before = 0; before < selectedIndex; ++before) {
        start += getTabWidth(context, items[before]);
    }

    scroll.reveal(context, start, getTabWidth(context, items[selectedIndex]), strip.width, !resized);
}

void Tabs::beginStrip(Painter& painter, Context& context, const math::Rect2D& strip) const {
    if (scroll.getMaximum() <= 0.0) {
        return;
    }

    painter.pushClip(strip);
    if (const std::optional<graphics2d::Renderer2D::Fade> fade = scroll.getFade(context, strip)) {
        painter.pushFade(strip, *fade);
    }
}

void Tabs::endStrip(Painter& painter, Context& context, const math::Rect2D& strip) const {
    if (scroll.getMaximum() <= 0.0) {
        return;
    }

    if (scroll.getFade(context, strip)) {
        painter.popFade();
    }

    painter.popClip();
}

void Tabs::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getContent();
    const math::Rect2D strip = getStrip(context, bounds);
    const int chosen = getSelectedIndex();
    Widgets::line(painter, {bounds.x, strip.getBottom()}, {bounds.getRight(), strip.getBottom()}, context.getMetric(Theme::Metric::BorderWidth), context.getColor(Theme::Color::Border));
    beginStrip(painter, context, strip);

    float x = strip.x;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const math::Rect2D tab = getTab(context, strip, x, getTabWidth(context, items[index]));
        x += tab.width;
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

    endStrip(painter, context, strip);
}

// The tab under the pointer lights unless the theme paints its tabs with images.
void Tabs::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (hoveredTab < 0 || static_cast<std::size_t>(hoveredTab) >= items.size()) {
        return;
    }

    Context& context = paintContext.getContext();
    const auto index = static_cast<std::size_t>(hoveredTab);
    const Theme::Surface surface = static_cast<int>(index) == getSelectedIndex() ? Theme::Surface::TabSelected : Theme::Surface::Tab;
    if (context.getSurface(surface) != nullptr) {
        return;
    }

    const math::Rect2D strip = getStrip(context, paintContext.getContent());
    float x = strip.x;
    for (std::size_t before = 0; before < index; ++before) {
        x += getTabWidth(context, items[before]);
    }

    beginStrip(painter, context, strip);
    Surfaces::fill(painter, getTab(context, strip, x, getTabWidth(context, items[index])), context.getColor(Theme::Color::Hover), context.getMetric(Theme::Metric::ControlRadius) * 0.5F);
    endStrip(painter, context, strip);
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
