#include "ui/components/inputs/ColorField.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/2d/graphics/Box2D.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/platform/TextInput.hpp"
#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/TextEditor.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void ColorField::describe(KindBuilder<ColorField>& builder) {
    builder.name("ColorField").parts({"surface", "swatch", "text"}).event<Changed>();
    builder.property<&ColorField::value>("value", {.invalidation = Invalidation::kLayout | Invalidation::kAccessibility, .flags = {.animate = true, .inspect = true}, .player = true});
    builder.property<&ColorField::alpha>("alpha", {.invalidation = Invalidation::kPaint, .flags = {.inspect = true}});
}

math::Vec2 ColorField::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    const float height = context.getMetric(Theme::Metric::ControlHeight);
    reportBaseline(Widgets::getAlignedBaseline(context, Theme::Font::Monospace, height));
    return {std::min(constraints.getAvailableWidth(), 280.0F), height};
}

void ColorField::render(Context& context, const math::Rect&) {
    const math::Rect& field = getBounds();
    const Widgets::Interaction state = Widgets::interact(context, field, context.getMetric(Theme::Metric::ControlRadius), "##color");

    if (takeFocusRequest()) {
        Widgets::focusItem(context, state.id, state.bounds);
    }

    if (state.clicked) {
        ImGui::OpenPopup("##picker");
        writeColor(entry, value, alpha);
    }

    if (!ImGui::IsPopupOpen("##picker")) {
        channelTargets.fill(0);
        return;
    }

    const float padding = context.getMetric(Theme::Metric::PanelPadding);
    const float height = measureSquare(context) + context.getMetric(Theme::Metric::ItemSpacing) + context.getMetric(Theme::Metric::ControlHeight);
    const std::optional<math::Rect> box = popup.begin(context, "##picker", padding, {kPickerWidth, height}, field, kPickerWidth);
    if (!box) {
        channelTargets.fill(0);
        return;
    }

    const Parts parts = place(context, *box);
    context.addPointerPart(parts.square, kSquarePart, true);
    context.addPointerPart(parts.hue, kHuePart, true);
    if (parts.opacity) {
        context.addPointerPart(*parts.opacity, kOpacityPart, true);
    }

    // The channels and the field join the focus and the screen readers in the order of reading, so the steps of a channel and the presses come before the text that follows the color.
    followValue();
    const bool stepped = describeChannels(context, parts);
    const bool pressed = pick(parts);
    const bool typed = type(context, parts.text);
    followValue();
    const AccessibilityTree::ValuePart text{.id = entryItem, .target = entryItem, .bounds = parts.text, .role = platform::AccessibilityElement::Role::TextField, .label = "Color", .value = entry, .actions = platform::AccessibilityElement::Activate};
    context.getAccessibility().addValuePart(context, text);
    if (stepped || pressed || typed) {
        invalidatePaint();
        context.emit(*this, Changed{.value = value.toHex()});
    }

    paintPicker(context, parts);
    popup.end(context);
}

// The square is as tall as it is wide, beside the bars, which are as wide as the knob of a slider, in the order of reading, and the field of the text spans the picker under them.
ColorField::Parts ColorField::place(Context& context, const math::Rect& box) const {
    const float bar = context.getMetric(Theme::Metric::SliderKnobSize);
    const float gap = context.getMetric(Theme::Metric::ItemSpacing);
    const float side = measureSquare(context);
    const math::Rect square{box.x, box.y, side, side};
    const math::Rect hue{square.getRight() + gap, box.y, bar, side};
    const math::Rect field{box.x, square.getBottom() + gap, box.width, context.getMetric(Theme::Metric::ControlHeight)};
    Parts parts{.square = context.mirror(square, box), .hue = context.mirror(hue, box), .opacity = std::nullopt, .text = context.mirror(field, box)};
    if (alpha) {
        parts.opacity = context.mirror({hue.getRight() + gap, box.y, bar, side}, box);
    }

    return parts;
}

float ColorField::measureSquare(Context& context) const {
    const float bars = alpha ? 2.0F : 1.0F;
    const float bar = context.getMetric(Theme::Metric::SliderKnobSize) + context.getMetric(Theme::Metric::ItemSpacing);
    return std::max(bar, kPickerWidth - bars * bar);
}

void ColorField::followValue() {
    if (value == pickedColor) {
        return;
    }

    const math::Color::Hsv read = value.toHsv();
    picked.alpha = read.alpha;
    picked.value = read.value;
    // A gray has no hue and black no saturation, which the picker keeps from before.
    if (read.value > 0.0F) {
        picked.saturation = read.saturation;
        if (read.saturation > 0.0F) {
            picked.hue = read.hue;
        }
    }

    pickedColor = value;
}

// The text follows the color while the person does not edit it. A text that reads as a color changes the color as the person types, and one that does not keeps the color and shows as invalid until the editing ends.
bool ColorField::type(Context& context, const math::Rect& field) {
    const platform::TextInput::Options input{.keyboard = platform::TextInput::Keyboard::Text, .returnKey = platform::TextInput::ReturnKey::Done, .capitalization = platform::TextInput::Capitalization::None};
    const TextEditor::Result typed = TextEditor::update(context, field, {}, entry, {.input = input, .invalid = entryInvalid}, entryLook);
    entryItem = typed.item;
    const bool editing = ImGui::IsItemActive();
    bool changed = false;
    if (typed.changed) {
        context.playSound(Theme::Sound::Type);
        const std::optional<math::Color> read = math::Color::parse(entry);
        entryInvalid = !read;
        if (read) {
            const math::Color next = alpha ? *read : read->withAlpha(1.0F);
            changed = next != value;
            value = next;
        }
    }

    if (!editing) {
        entryInvalid = false;
        writeColor(entry, value, alpha);
    }

    return changed;
}

// A field without opacity writes the color as "#RRGGBB", since its opacity is always full.
void ColorField::writeColor(std::string& written, math::Color color, bool opacity) {
    written = color.toHex();
    if (!opacity) {
        written.erase(1, 2);
    }
}

// Each part follows the pointer that pressed it wherever the pointer goes, clamped to the part: the square sets the saturation along its width and the value up its height, the bar of hue the hue down its height and the bar of opacity the opacity up its height.
bool ColorField::pick(const Parts& parts) {
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (!press || !press->isHeld()) {
        return false;
    }

    const math::Vec2 at = press->position;
    const auto share = [](float from, float length, float position) { return std::clamp((position - from) / std::max(1.0F, length), 0.0F, 1.0F); };
    if (press->part == kSquarePart) {
        picked.saturation = share(parts.square.x, parts.square.width, at.x);
        picked.value = 1.0F - share(parts.square.y, parts.square.height, at.y);
    } else if (press->part == kHuePart) {
        picked.hue = share(parts.hue.y, parts.hue.height, at.y);
    } else if (press->part == kOpacityPart && parts.opacity) {
        picked.alpha = 1.0F - share(parts.opacity->y, parts.opacity->height, at.y);
    } else {
        return false;
    }

    return commitPicked();
}

// The value of each channel reads as people see it, the hue in degrees around the wheel and the others as a percent.
bool ColorField::describeChannels(Context& context, const Parts& parts) {
    const std::array<std::optional<math::Rect>, kChannelCount> areas{parts.square, parts.square, parts.hue, parts.opacity};
    for (std::size_t index = 0; index < kChannelCount; ++index) {
        channelTargets[index] = 0;
        if (!areas[index]) {
            continue;
        }

        const auto channel = static_cast<Channel>(index);
        const ImGuiID target = ImGui::GetID(kChannelTargets[index]);
        channelTargets[index] = target;
        if (channel != Channel::Brightness) {
            context.getFocus().addTarget(target, *areas[index], getSteps(channel));
        }

        std::string& shown = context.getFrameText();
        writeChannel(shown, channel, getChannel(channel));
        const AccessibilityTree::ValuePart part{
            .id = ImGui::GetID(kChannelItems[index]),
            .target = target,
            .bounds = *areas[index],
            .role = platform::AccessibilityElement::Role::Slider,
            .label = kChannelLabels[index],
            .value = shown,
            .actions = platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement,
            .increase = kChannelIncreases[index],
        };
        context.getAccessibility().addValuePart(context, part);
    }

    const std::optional<FocusDirection> direction = takeFocusDirection(context);
    if (!direction) {
        return false;
    }

    const std::optional<Step> step = findStep(*direction);
    if (!step) {
        return false;
    }

    const double size = step->channel == Channel::Hue ? kHueStepDegrees / 360.0 : kShareStep;
    const double moved = Widgets::snap(getChannel(step->channel) + size * step->sign, 0.0, 1.0, size);
    setChannel(step->channel, static_cast<float>(moved));
    return commitPicked();
}

// A direction along the axis of a channel whose target holds the focus steps that channel, toward the end that the direction points at.
std::optional<ColorField::Step> ColorField::findStep(FocusDirection direction) const noexcept {
    const ImGuiID focused = GImGui->NavId;
    for (std::size_t index = 0; index < kChannelCount; ++index) {
        const FocusDirection increase = kChannelIncreases[index];
        if (channelTargets[index] != 0 && channelTargets[index] == focused && isAlong(direction, increase)) {
            return Step{.channel = static_cast<Channel>(index), .sign = direction == increase ? 1 : -1};
        }
    }

    return std::nullopt;
}

// The target of a channel takes the directions along its axes while the channel can still move that way, so a press at the end of a channel moves the focus on, out of the square or across the bars.
FocusNavigator::Steps ColorField::getSteps(Channel channel) const noexcept {
    switch (channel) {
    case Channel::Saturation:
    case Channel::Brightness:
        return {.left = picked.saturation > 0.0F, .right = picked.saturation < 1.0F, .up = picked.value < 1.0F, .down = picked.value > 0.0F};
    case Channel::Hue:
        return {.up = picked.hue > 0.0F, .down = picked.hue < 1.0F};
    case Channel::Opacity:
        return {.up = picked.alpha < 1.0F, .down = picked.alpha > 0.0F};
    }

    return {};
}

bool ColorField::isAlong(FocusDirection direction, FocusDirection axis) noexcept {
    const bool across = direction == FocusDirection::Left || direction == FocusDirection::Right;
    return across == (axis == FocusDirection::Left || axis == FocusDirection::Right);
}

float ColorField::getChannel(Channel channel) const noexcept {
    switch (channel) {
    case Channel::Saturation:
        return picked.saturation;
    case Channel::Brightness:
        return picked.value;
    case Channel::Hue:
        return picked.hue;
    case Channel::Opacity:
        return picked.alpha;
    }

    return 0.0F;
}

void ColorField::setChannel(Channel channel, float share) noexcept {
    switch (channel) {
    case Channel::Saturation:
        picked.saturation = share;
        break;
    case Channel::Brightness:
        picked.value = share;
        break;
    case Channel::Hue:
        picked.hue = share;
        break;
    case Channel::Opacity:
        picked.alpha = share;
        break;
    }
}

void ColorField::writeChannel(std::string& written, Channel channel, float share) {
    written.clear();
    if (channel == Channel::Hue) {
        Typography::appendNumber(written, std::round(share * 360.0F), 0);
        written.append(" degrees");
        return;
    }

    Typography::appendNumber(written, std::round(share * 100.0F), 0);
    written.append("%");
}

bool ColorField::commitPicked() {
    const math::Color next = math::Color::fromHsv(picked.hue, picked.saturation, picked.value, alpha ? picked.alpha : 1.0F);
    pickedColor = next;
    if (next == value) {
        return false;
    }

    value = next;
    return true;
}

// The square blends from white to the hue across and darkens to black down, the bar of hue runs through every hue down, and the bar of opacity fades the color out up over a checkerboard. A ring marks the color on the square and a line its place on each bar.
void ColorField::paintPicker(Context& context, const Parts& parts) const {
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    const math::Color hue = math::Color::fromHsv(picked.hue, 1.0F, 1.0F);
    const math::Color opaque = math::Color::fromHsv(picked.hue, picked.saturation, picked.value);
    const math::Color border = context.getColor(Theme::Color::BorderStrong);

    graphics2d::Box2D across;
    across.background.gradient = graphics::Gradient({{.offset = 0.0F, .color = math::Color::white()}, {.offset = 1.0F, .color = hue}});
    painter.drawBox(parts.square, across);
    graphics2d::Box2D down;
    graphics::Gradient darkening({{.offset = 0.0F, .color = math::Color::transparent()}, {.offset = 1.0F, .color = math::Color::black()}});
    darkening.setAngle(math::Math::kPi * 0.5F);
    down.background.gradient = darkening;
    down.border.sides.fill({.width = 1.0F, .color = border});
    painter.drawBox(parts.square, down);

    graphics2d::Box2D hues;
    std::array<math::Color, 7> stops{};
    for (std::size_t index = 0; index < stops.size(); ++index) {
        stops[index] = math::Color::fromHsv(static_cast<float>(index) / static_cast<float>(stops.size() - 1), 1.0F, 1.0F);
    }

    graphics::Gradient spectrum = graphics::Gradient::fromColors(stops);
    spectrum.setAngle(math::Math::kPi * 0.5F);
    hues.background.gradient = spectrum;
    hues.border.sides.fill({.width = 1.0F, .color = border});
    painter.drawBox(parts.hue, hues);

    if (parts.opacity) {
        const math::Rect& bar = *parts.opacity;
        const float cell = bar.width * kCheckerShare;
        painter.pushClip(bar);
        painter.drawShape({.bounds = bar, .color = math::Color::white()});
        for (float y = bar.y; y < bar.getBottom(); y += cell) {
            const bool shifted = static_cast<int>((y - bar.y) / cell) % 2 == 1;
            painter.drawShape({.bounds = {shifted ? bar.x + cell : bar.x, y, cell, cell}, .color = math::Color::fromHex(0xCCCCCCFFU)});
        }

        painter.popClip();
        graphics2d::Box2D fading;
        graphics::Gradient fade({{.offset = 0.0F, .color = opaque}, {.offset = 1.0F, .color = opaque.withAlpha(0.0F)}});
        fade.setAngle(math::Math::kPi * 0.5F);
        fading.background.gradient = fade;
        fading.border.sides.fill({.width = 1.0F, .color = border});
        painter.drawBox(bar, fading);
    }

    const float ring = context.getMetric(Theme::Metric::SliderKnobSize) * 0.5F;
    const math::Vec2 spot{parts.square.x + picked.saturation * parts.square.width, parts.square.y + (1.0F - picked.value) * parts.square.height};
    painter.drawShape({.kind = graphics2d::Shape::Kind::Ellipse, .bounds = math::Rect::fromCenter(spot, {ring * 2.0F, ring * 2.0F}), .color = opaque, .borderWidth = 2.0F, .borderColor = math::Color::white()});
    painter.drawShape({.kind = graphics2d::Shape::Kind::Ellipse, .bounds = math::Rect::fromCenter(spot, {ring * 2.0F + 2.0F, ring * 2.0F + 2.0F}), .color = math::Color::transparent(), .borderWidth = 1.0F, .borderColor = math::Color::black().withAlpha(0.5F)});
    paintMarker(painter, parts.hue, picked.hue);
    if (parts.opacity) {
        paintMarker(painter, *parts.opacity, 1.0F - picked.alpha);
    }

    TextEditor::paintAlone(painter, context, entryLook);

    // The rings of the channel and of the text that hold the focus paint over the picker, since the layers of the field lie under its popup.
    const std::array<std::optional<math::Rect>, kChannelCount> areas{parts.square, parts.square, parts.hue, parts.opacity};
    for (std::size_t index = 0; index < kChannelCount; ++index) {
        if (areas[index] && static_cast<Channel>(index) != Channel::Brightness) {
            paintFocusRing(painter, context, *areas[index], channelTargets[index], 0.0F);
        }
    }

    paintFocusRing(painter, context, parts.text, entryItem, context.getMetric(Theme::Metric::ControlRadius));
    context.play(list);
}

void ColorField::paintFocusRing(Painter& painter, Context& context, const math::Rect& area, ImGuiID item, float radius) const {
    if (item == 0 || !context.getFocus().isRingShown(item)) {
        return;
    }

    const graphics2d::Box2D::Outline& outline = getPartStyle("focusRing").box.outline;
    Widgets::paintFocusRing(painter, context, area.expanded(outline.offset + outline.width), radius, false, outline);
}

// A marker is a white line across the bar at a share of its height, edged in dark so it shows on every color.
void ColorField::paintMarker(Painter& painter, const math::Rect& bar, float share) {
    const float y = bar.y + share * bar.height;
    painter.drawShape({.bounds = {bar.x - 2.0F, y - 2.0F, bar.width + 4.0F, 4.0F}, .radii = {2.0F, 2.0F, 2.0F, 2.0F}, .color = math::Color::white(), .borderWidth = 1.0F, .borderColor = math::Color::black().withAlpha(0.5F)});
}

// The swatch and the color in text paint over the field, whose fill follows the pointer and paints as the highlight.
void ColorField::paint(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const math::Rect& content = paintContext.getContent();
    const float padding = context.getMetric(Theme::Metric::ControlPaddingY);
    const math::Rect swatch = context.mirror({content.x + padding, content.y + padding, content.height - padding * 2.0F, content.height - padding * 2.0F}, content);
    const float radius = context.getMetric(Theme::Metric::ControlRadius) * 0.5F;
    painter.drawShape({.bounds = swatch, .radii = {radius, radius, radius, radius}, .color = value, .borderWidth = 1.0F, .borderColor = context.getColor(Theme::Color::BorderStrong)});

    std::string& text = context.getFrameText();
    writeColor(text, value, alpha);

    const math::Rect textBounds = context.mirror(math::Rect::fromMinMax({content.x + content.height, content.y}, {content.getRight() - padding, content.getBottom()}), content);
    Typography::drawAligned(painter, context, Theme::Font::Monospace, textBounds, context.getColor(Theme::Color::Text), text, Alignment::Start);
}

void ColorField::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const bool hovering = getInteraction().has(InteractionState::State::Hovered);
    Surfaces::draw(painter, context, Theme::Surface::Field, paintContext.getBounds(), context.getColor(hovering ? Theme::Color::BorderStrong : Theme::Color::Raised), context.getColor(Theme::Color::Border));
}

// The field reads its color as the text it shows, since the engine names no colors.
bool ColorField::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Button;
    element.actions = platform::AccessibilityElement::Activate;
    writeColor(element.value, value, alpha);
    return true;
}

} // namespace haylen::ui
