#include "ui/components/inputs/RangeSlider.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/ui/AccessibilityTree.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void RangeSlider::describe(KindBuilder<RangeSlider>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags animated{.animate = true, .inspect = true};
    builder.name("RangeSlider").parts({"track", "fill", "knob"}).event<Changed>();
    builder.property<&RangeSlider::low>("low", {.invalidation = Invalidation::kPaint, .flags = animated, .player = true});
    builder.property<&RangeSlider::high>("high", {.invalidation = Invalidation::kPaint, .flags = animated, .player = true});
    builder.property<&RangeSlider::minimum>("min", {.invalidation = measured, .minimum = -Widgets::kSliderLimit, .maximum = Widgets::kSliderLimit, .flags = animated});
    builder.property<&RangeSlider::maximum>("max", {.invalidation = measured, .minimum = -Widgets::kSliderLimit, .maximum = Widgets::kSliderLimit, .flags = animated});
    builder.property<&RangeSlider::step>("step", {.invalidation = measured, .minimum = 0.0, .flags = animated});
    builder.property<&RangeSlider::showValue>("showValue", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&RangeSlider::decimals>("decimals", {.invalidation = measured, .minimum = 0, .maximum = Typography::kMaxDecimals, .flags = {.inspect = true}});
}

void RangeSlider::completeProperties(const PropertyReader& reader) {
    if (minimum >= maximum) {
        reader.fail("min", "must be smaller than \"max\"");
    }

    if (reader.has("low") && reader.has("high") && low > high) {
        reader.fail("low", "must not be greater than \"high\"");
    }

    // An end given alone that passes the other end, such as where the player left it, takes that end along.
    low = std::clamp(low, minimum, maximum);
    high = std::clamp(high, minimum, maximum);
    if (low > high && !reader.has("low")) {
        low = high;
    }

    high = std::max(low, high);
}

math::Vec2 RangeSlider::measureContent(LayoutContext& layout, const Constraints& constraints) {
    Context& context = layout.getContext();
    return {std::min(constraints.getAvailableWidth(), 420.0F), context.getMetric(Theme::Metric::ControlHeight)};
}

void RangeSlider::render(Context& context, const math::Rect& bounds) {
    const Parts parts = place(context, bounds);
    bool changed = follow(context, parts.area, parts.track);
    const ImGuiID itemId = ImGui::GetItemID();

    if (takeFocusRequest()) {
        Widgets::focusItem(context);
    }

    if (GImGui->NavActivatePressedId == itemId) {
        highActive = !highActive;
        invalidateHighlight();
    }

    if (const std::optional<FocusDirection> direction = takeFocusDirection(context)) {
        const double amount = (step > 0.0 ? step : (maximum - minimum) / kFocusSteps) * Widgets::getStep(context, *direction);
        double& moved = highActive ? high : low;
        const double next = std::clamp(Widgets::snap(moved + amount, minimum, maximum, step), highActive ? low : minimum, highActive ? maximum : high);
        changed = changed || next != moved;
        moved = next;
    }

    const bool ring = context.getFocus().isRingShown(itemId);
    const bool pressed = GImGui->ActiveId == itemId;
    if (pressed) {
        context.keepDrag(itemId);
    }

    if (ring != ringShown || pressed != held) {
        ringShown = ring;
        held = pressed;
        invalidateHighlight();
    }

    // The knobs move in the highlight, and the shown range is part of the paint.
    if (changed) {
        context.playSound(Theme::Sound::Step);
        context.emit(*this, Changed{.low = low, .high = high});
        if (showValue) {
            invalidatePaint();
        } else {
            invalidateHighlight();
        }
    }
}

void RangeSlider::paint(PaintContext& paintContext, Painter& painter) {
    if (!showValue) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect& bounds = paintContext.getContent();
    const Parts parts = place(context, bounds);
    std::string& range = context.getFrameText();
    Typography::appendNumber(range, low, decimals);
    range.append(" - ");
    Typography::appendNumber(range, high, decimals);
    Typography::drawAligned(painter, context, Theme::Font::Body, context.mirror({bounds.getRight() - parts.label, bounds.y, parts.label, bounds.height}, bounds), context.getColor(Theme::Color::TextMuted), range, Alignment::End);
}

void RangeSlider::paintHighlight(PaintContext& paintContext, Painter& painter) {
    Context& context = paintContext.getContext();
    const Parts parts = place(context, paintContext.getContent());
    const float trackHeight = parts.track.height;
    const math::Rect groove = parts.track.inset(Surfaces::getPadding(context, Theme::Surface::Track));
    Surfaces::draw(painter, context, Theme::Surface::Track, parts.track, context.getColor(Theme::Color::BorderStrong), std::nullopt, trackHeight * 0.5F);

    const float from = toPosition(context, low, groove);
    const float to = toPosition(context, high, groove);
    Surfaces::draw(painter, context, Theme::Surface::TrackFill, {std::min(from, to), groove.y, std::fabs(to - from), groove.height}, context.getColor(Theme::Color::Accent), std::nullopt, groove.height * 0.5F);

    paintKnob(painter, context, parts.area, toPosition(context, low, parts.track), ringShown && !highActive, held && !highActive);
    paintKnob(painter, context, parts.area, toPosition(context, high, parts.track), ringShown && highActive, held && highActive);
}

// The track runs between the centers of the knobs at the ends, beside the room of the shown range.
RangeSlider::Parts RangeSlider::place(Context& context, const math::Rect& bounds) const {
    const float label = showValue ? measureLabel(context) : 0.0F;
    const math::Rect area = context.mirror({bounds.x, bounds.y, std::max(0.0F, bounds.width - label), bounds.height}, bounds);
    const float knob = context.getMetric(Theme::Metric::SliderKnobSize);
    const float trackHeight = context.getMetric(Theme::Metric::SliderTrackHeight);
    const math::Rect track{area.x + knob * 0.5F, std::floor(area.getCenter().y - trackHeight * 0.5F), std::max(0.0F, area.width - knob), trackHeight};
    return {.area = area, .track = track, .label = label};
}

// The shown range takes the room of its widest text, with both ends as wide as the wider end of the track, so the track keeps its length while the knobs move, and at least the value width of the theme, so its track lines up with the tracks of the sliders of its column.
float RangeSlider::measureLabel(Context& context) const {
    std::string& first = context.getFrameText();
    Typography::appendNumber(first, minimum, decimals);
    std::string& last = context.getFrameText();
    Typography::appendNumber(last, maximum, decimals);
    const std::string_view wider = Typography::measure(context, Theme::Font::Body, first).x > Typography::measure(context, Theme::Font::Body, last).x ? first : last;

    std::string& both = context.getFrameText();
    both.append(wider).append(" - ").append(wider);
    const float widest = Typography::measure(context, Theme::Font::Body, both).x;
    return std::max(widest, context.getMetric(Theme::Metric::SliderValueWidth)) + context.getMetric(Theme::Metric::ItemSpacing);
}

// The range grows toward the end of the UI, the left of a right-to-left UI.
float RangeSlider::toPosition(const Context& context, double amount, const math::Rect& track) const noexcept {
    const float along = track.width * static_cast<float>((amount - minimum) / (maximum - minimum));
    return context.isRightToLeft() ? track.getRight() - along : track.x + along;
}

// The pointer grabs the knob nearer to where it presses and drags it up to the other knob, the way ImGui's own slider follows the mouse and touch.
bool RangeSlider::follow(Context& context, const math::Rect& bounds, const math::Rect& track) {
    ImGuiContext& state = *GImGui;
    ImGuiWindow* window = ImGui::GetCurrentWindow();
    const ImGuiID itemId = ImGui::GetID("##range");
    const ImRect box = ImGuiConverter::toImRect(bounds);
    const bool shown = ImGui::ItemAdd(box, itemId);
    context.takePointer(bounds);
    context.getFocus().addTarget(itemId, bounds);

    if (!shown) {
        return false;
    }

    const PointerFrame& frame = context.getBackend().getPointer();
    const float pointer = frame.getLastPosition().x;
    if (ImGui::ItemHoverable(box, itemId, state.LastItemData.ItemFlags) && ImGui::IsMouseClicked(0, ImGuiInputFlags_None, itemId)) {
        ImGui::SetKeyOwner(ImGuiKey_MouseLeft, itemId);
        ImGui::SetActiveID(itemId, window);

        if (context.getFocus().isFocusable()) {
            ImGui::SetFocusID(itemId, window);
        }

        ImGui::FocusWindow(window);
        const float highX = toPosition(context, high, track);
        const float toLow = std::fabs(pointer - toPosition(context, low, track));
        const float toHigh = std::fabs(pointer - highX);
        highActive = toHigh < toLow || (toHigh == toLow && (context.isRightToLeft() ? pointer < highX : pointer > highX));
    }

    Widgets::showFocusRing(context, bounds, itemId, bounds.height * 0.5F);

    if (state.ActiveId != itemId) {
        return false;
    }

    if (!frame.isDown()) {
        ImGui::ClearActiveID();
        return false;
    }

    const float along = context.isRightToLeft() ? track.getRight() - pointer : pointer - track.x;
    const double picked = Widgets::snap(minimum + static_cast<double>(std::clamp(along / std::max(1.0F, track.width), 0.0F, 1.0F)) * (maximum - minimum), minimum, maximum, step);
    double& moved = highActive ? high : low;
    const double next = std::clamp(picked, highActive ? low : minimum, highActive ? maximum : high);
    const bool changed = next != moved;
    moved = next;
    return changed;
}

void RangeSlider::paintKnob(Painter& painter, Context& context, const math::Rect& bounds, float x, bool active, bool pressed) {
    const float knob = context.getMetric(Theme::Metric::SliderKnobSize);
    const math::Rect area{x - knob * 0.5F, std::floor(bounds.getCenter().y - knob * 0.5F), knob, knob};
    const math::Color fill = context.getColor(Theme::Color::OnAccent);
    Surfaces::draw(painter, context, Theme::Surface::Knob, area, pressed ? math::Color{fill.r * 0.85F, fill.g * 0.85F, fill.b * 0.85F, fill.a} : fill, context.getColor(Theme::Color::Accent), knob * 0.5F);

    if (active) {
        const float width = context.getMetric(Theme::Metric::FocusWidth);
        const float outer = knob * 0.5F + 4.0F + width * 0.5F;
        Surfaces::outline(painter, math::Rect::fromCenter(area.getCenter(), {outer * 2.0F, outer * 2.0F}), context.getColor(Theme::Color::Focus), outer, width);
    }
}

bool RangeSlider::describeAccessibility(Context&, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Slider;
    Typography::appendNumber(element.value, low, decimals);
    element.value.append(" - ");
    Typography::appendNumber(element.value, high, decimals);
    element.actions = platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement;
    return true;
}

} // namespace haylen::ui
