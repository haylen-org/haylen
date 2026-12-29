#include "ui/components/choices/SegmentedControl.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "haylen/text/Layout.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void SegmentedControl::describe(KindBuilder<SegmentedControl>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("SegmentedControl").parts({"surface", "segment", "label"}).event<Changed>();
    builder.custom<&SegmentedControl::readItems, &SegmentedControl::writeItems>("items", {.invalidation = measured});
    builder.property<&SegmentedControl::selected>("selected", {.invalidation = Invalidation::kPaint | Invalidation::kAccessibility, .flags = {.inspect = true}, .player = true});
}

void SegmentedControl::readItems(PropertyReader& reader, std::string_view name, Invalidation what) {
    ChoiceItem::readList(reader, name, what, items);
}

core::Json SegmentedControl::writeItems(std::string_view) const {
    return ChoiceItem::writeList(items);
}

// The control is as wide as its segments with every label at full size, and grows taller when its labels wrap in less room. It reports the baseline of the label of its first segment, which draws centered across the height inside its padding.
math::Vec2 SegmentedControl::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    float widest = 0.0F;
    for (const ChoiceItem& item : items) {
        widest = std::max(widest, Typography::measure(context, Theme::Font::Button, context.getText(item.text)).x);
    }

    const math::Insets padding = getPadding(context);
    const float segment = widest + context.getMetric(Theme::Metric::TabPaddingX) * 2.0F;
    const float width = std::min(constraints.getAvailableWidth(), segment * static_cast<float>(items.size()) + padding.getHorizontal());
    const float labelInset = layOut(context, std::max(0.0F, width - padding.getHorizontal()));
    float tallest = 0.0F;
    std::shared_ptr<const text::Layout> firstLabel;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const float room = std::max(1.0F, widths[index] - labelInset * 2.0F);
        std::shared_ptr<const text::Layout> laid = Typography::layout(context, Theme::Font::Button, context.getText(items[index].text), getLabelStyle(context, room));
        tallest = std::max(tallest, laid->size.y);
        if (index == 0) {
            firstLabel = std::move(laid);
        }
    }

    const float height = std::max(context.getMetric(Theme::Metric::ControlHeight), tallest + context.getMetric(Theme::Metric::ControlPaddingY) + padding.getVertical());
    if (firstLabel) {
        const float top = padding.top + (height - padding.getVertical() - firstLabel->size.y) * 0.5F;
        reportBaseline(top + Widgets::getFirstBaseline(context, Theme::Font::Button, *firstLabel));
    }

    return {width, height};
}

// The segments sit the knob inset of the theme inside the border of a flat control, as the knob of a switch sits inside its track, or inside the padding of the image of a themed one.
math::Insets SegmentedControl::getPadding(Context& context) const {
    if (context.getSurface(Theme::Surface::Segment) != nullptr) {
        return Surfaces::getPadding(context, Theme::Surface::Segment);
    }

    return math::Insets::uniform(context.getMetric(Theme::Metric::BorderWidth) + context.getMetric(Theme::Metric::ToggleKnobInset));
}

// Segments share the width equally while every label fits with the tab padding on both sides. With less room each segment takes its label and the padding and the rest is shared equally, and with less still the padding shrinks to the content spacing and the labels draw smaller, down to the least scale. Below it the labels wrap between their words at that scale, or smaller when their longest words do not fit side by side, and each segment takes its longest word and a share of the room left in proportion to the rest of its label, so no word ever breaks. Returns the padding the labels keep.
float SegmentedControl::layOut(Context& context, float width) {
    widths.clear();
    labelScale = 1.0F;
    labelsWrap = false;
    float labels = 0.0F;
    float widest = 0.0F;
    for (const ChoiceItem& item : items) {
        widths.push_back(Typography::measure(context, Theme::Font::Button, context.getText(item.text)).x);
        labels += widths.back();
        widest = std::max(widest, widths.back());
    }

    const auto count = static_cast<float>(items.size());
    const float tab = context.getMetric(Theme::Metric::TabPaddingX);
    if ((widest + tab * 2.0F) * count <= width) {
        std::ranges::fill(widths, width / count);
        return tab;
    }

    const float padding = std::max(context.getMetric(Theme::Metric::ContentSpacing), std::min(tab, (width - labels) / (count * 2.0F)));
    const float room = std::max(0.0F, width - padding * 2.0F * count);
    if (labels <= room) {
        for (float& segment : widths) {
            segment += (room - labels) / count + padding * 2.0F;
        }

        return padding;
    }

    if (room >= labels * kMinLabelScale) {
        labelScale = room / labels;
        for (float& segment : widths) {
            segment = segment * labelScale + padding * 2.0F;
        }

        return padding;
    }

    words.clear();
    float longest = 0.0F;
    float rest = 0.0F;
    for (std::size_t index = 0; index < items.size(); ++index) {
        words.push_back(getLongestWord(context, context.getText(items[index].text)));
        longest += words.back();
        rest += widths[index] - words.back();
    }

    const float wordsRoom = std::max(0.0F, room - kWordRoom * count);
    labelScale = longest > 0.0F ? std::min(kMinLabelScale, wordsRoom / longest) : kMinLabelScale;
    labelsWrap = true;
    const float spare = std::max(0.0F, wordsRoom - longest * labelScale);
    for (std::size_t index = 0; index < widths.size(); ++index) {
        const float share = rest > 0.0F ? (widths[index] - words[index]) / rest : 1.0F / count;
        widths[index] = words[index] * labelScale + kWordRoom + spare * share + padding * 2.0F;
    }

    return padding;
}

// The longest run of a label between its spaces at the full size of its font, which its segment keeps room for at the scale of the labels so the word never breaks.
float SegmentedControl::getLongestWord(Context& context, std::string_view label) {
    float longest = 0.0F;
    while (!label.empty()) {
        const std::size_t end = label.find(' ');
        longest = std::max(longest, Typography::measure(context, Theme::Font::Button, label.substr(0, end)).x);
        label = end == std::string_view::npos ? std::string_view() : label.substr(end + 1);
    }

    return longest;
}

// A label takes the scale of the layout and wraps in the room of its segment only once the labels are at their least scale, so a label that fits never wraps on the rounding of its width.
text::Style SegmentedControl::getLabelStyle(Context& context, float width) const {
    text::Style style = Typography::getStyle(context, Theme::Font::Button, labelsWrap ? width : -1.0F, labelsWrap ? text::Alignment::Center : text::Alignment::Start);
    style.size *= labelScale;
    return style;
}

void SegmentedControl::render(Context& context, const math::Rect2D& bounds) {
    const float outer = context.getMetric(Theme::Metric::ControlRadius);
    segmentStates.resize(items.size());
    if (items.empty()) {
        return;
    }

    // Segments share the width as `layOut` divides it and each picks itself on a click. The whole control takes the focus and the presses around its segments, which lie over it.
    const int current = ChoiceItem::indexOf(items, selected);
    const math::Insets padding = getPadding(context);
    const math::Rect2D inner = bounds.inset(padding);
    const float radius = Surfaces::getInnerRadius(outer, std::max(padding.left, padding.top));
    labelPadding = layOut(context, inner.width);
    const Widgets::Interaction body = Widgets::interact(context, getBounds(), outer, "##segments");
    // A screen reader finds the focus of the control on the picked segment, or on the first one that can be picked.
    const int focused = current >= 0 ? current : findNext(current, 1, false);
    std::optional<int> clicked;
    float offset = 0.0F;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const math::Rect2D segment = getSegment(context, inner, offset, widths[index]);
        offset += widths[index];
        context.pushId(item.id.c_str());
        context.beginDisabled(!item.enabled);
        const Widgets::Interaction state = Widgets::interact(context, segment, radius, "##segment", false);
        segmentStates[index] = state.state;
        context.nameItem(item.id, segment);

        const bool chosen = static_cast<int>(index) == current;
        const std::uint8_t states = (chosen ? platform::AccessibilityElement::Checked : 0) | (context.isDisabled() ? platform::AccessibilityElement::Disabled : 0);
        context.getAccessibility().addOption(context, state.id, static_cast<int>(index) == focused ? body.id : 0, segment, platform::AccessibilityElement::Role::RadioButton, context.getText(item.text), states);
        context.endDisabled();
        context.popId();

        if (state.clicked || context.getAccessibility().takePress(state.id)) {
            clicked = static_cast<int>(index);
        }
    }

    if (takeFocusRequest()) {
        Widgets::focusItem(context, body.id, body.bounds);
    }

    if (clicked) {
        select(context, *clicked);
    } else if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        select(context, findNext(current, Widgets::getStep(context, *direction), false));
    } else if (body.clicked) {
        select(context, findNext(current, 1, true));
    }
}

math::Rect2D SegmentedControl::getSegment(const Context& context, const math::Rect2D& inner, float offset, float width) {
    const float density = context.getBackend().getDensity().x;
    const float start = LayoutContext::roundTo(inner.x + offset, density);
    return context.mirror({start, inner.y, LayoutContext::roundTo(inner.x + offset + width, density) - start, inner.height}, inner);
}

// The picked segment is a pill inside the padding of the control, rounded on every corner with the curve of the control inside that padding, so it never covers its rim and its corners stay concentric with its corners. The hovered segments paint as the highlight between the control and the pill.
void SegmentedControl::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect2D& bounds = paintContext.getBounds();
    const float outer = context.getMetric(Theme::Metric::ControlRadius);
    Surfaces::draw(painter, context, Theme::Surface::Segment, bounds, context.getColor(Theme::Color::Raised), context.getColor(Theme::Color::Border), outer);
    painter.drawLayer(PaintLayer::Highlight);
    if (items.empty() || widths.size() != items.size()) {
        return;
    }

    const int current = ChoiceItem::indexOf(items, selected);
    const math::Insets padding = getPadding(context);
    const math::Rect2D inner = paintContext.getContent().inset(padding);
    const float radius = Surfaces::getInnerRadius(outer, std::max(padding.left, padding.top));
    float offset = 0.0F;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const ChoiceItem& item = items[index];
        const math::Rect2D segment = getSegment(context, inner, offset, widths[index]);
        offset += widths[index];
        const bool chosen = static_cast<int>(index) == current;
        if (!item.enabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        if (chosen) {
            Surfaces::draw(painter, context, Theme::Surface::SegmentSelected, segment, context.getColor(Theme::Color::Accent), std::nullopt, radius);
        }

        if (index > 0 && !chosen && static_cast<int>(index) != current + 1) {
            const float thickness = context.getMetric(Theme::Metric::BorderWidth);
            const float edge = (context.isRightToLeft() ? segment.getRight() : segment.x) - thickness * 0.5F;
            Widgets::line(painter, {edge, segment.y + segment.height * 0.25F}, {edge, segment.getBottom() - segment.height * 0.25F}, thickness, context.getColor(Theme::Color::Border));
        }

        paintLabel(painter, context, segment.inset({labelPadding, 0.0F, labelPadding, 0.0F}), context.getText(item.text), context.getColor(chosen ? Theme::Color::OnAccent : Theme::Color::Text));

        if (!item.enabled) {
            painter.popOpacity();
        }
    }
}

void SegmentedControl::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    if (items.empty() || widths.size() != items.size() || segmentStates.size() != items.size()) {
        return;
    }

    const int current = ChoiceItem::indexOf(items, selected);
    const math::Insets padding = getPadding(context);
    const math::Rect2D inner = paintContext.getContent().inset(padding);
    const float radius = Surfaces::getInnerRadius(context.getMetric(Theme::Metric::ControlRadius), std::max(padding.left, padding.top));
    float offset = 0.0F;
    for (std::size_t index = 0; index < items.size(); ++index) {
        const math::Rect2D segment = getSegment(context, inner, offset, widths[index]);
        offset += widths[index];
        const InteractionState& state = segmentStates[index];
        if (static_cast<int>(index) == current || !state.has(InteractionState::State::Hovered)) {
            continue;
        }

        const bool disabled = !items[index].enabled;
        if (disabled) {
            painter.pushOpacity(context.getMetric(Theme::Metric::DisabledOpacity));
        }

        Surfaces::fill(painter, segment, context.getColor(state.has(InteractionState::State::Pressed) ? Theme::Color::Pressed : Theme::Color::Hover), radius);

        if (disabled) {
            painter.popOpacity();
        }
    }
}

// Wrapped lines center themselves in the room of the label, and a single line centers as a whole.
void SegmentedControl::paintLabel(Painter& painter, Context& context, const math::Rect2D& area, std::string_view label, math::Color color) const {
    text::Style style = getLabelStyle(context, std::max(1.0F, area.width));
    style.color = color;
    const math::Vec2 size = Typography::layout(context, Theme::Font::Button, label, style)->size;
    const float x = style.maxWidth > 0.0F ? area.x : area.x + (area.width - size.x) * 0.5F;
    Typography::drawLayout(painter, context, Theme::Font::Button, label, style, {x, area.y + (area.height - size.y) * 0.5F});
}

// Without a selection the search starts just outside the end it moves away from, so it can reach every segment.
int SegmentedControl::findNext(int from, int direction, bool wrap) const {
    const auto count = static_cast<int>(items.size());
    const int before = direction > 0 ? -1 : count;
    const int origin = from >= 0 ? from : before;
    const int steps = from >= 0 ? count - 1 : count;
    for (int step = 1; step <= steps; ++step) {
        const int index = origin + direction * step;
        if (!wrap && (index < 0 || index >= count)) {
            break;
        }

        if (items[static_cast<std::size_t>((index % count + count) % count)].enabled) {
            return (index % count + count) % count;
        }
    }

    return from;
}

void SegmentedControl::select(Context& context, int index) {
    if (index < 0 || items[static_cast<std::size_t>(index)].id == selected) {
        return;
    }

    selected = items[static_cast<std::size_t>(index)].id;
    invalidatePaint();
    context.playSound(Theme::Sound::Toggle);
    context.emit(*this, Changed{.selected = selected});
}

bool SegmentedControl::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::RadioGroup;
    return true;
}

} // namespace haylen::ui
