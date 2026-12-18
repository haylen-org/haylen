#include "ui/components/overlays/Window.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include <imgui.h>
#include <imgui_internal.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/PaintContext.hpp"
#include "haylen/ui/paint/PaintLayer.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/Typography.hpp"
#include "ui/Widgets.hpp"

namespace haylen::ui {

void Window::describe(KindBuilder<Window>& builder) {
    const Invalidation measured = Invalidation::kLayout | Invalidation::kAccessibility;
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("Window").parts({"surface", "titleBar", "title", "close"}).event<Moved>().event<Closed>();
    describeLinear(builder);
    builder.property<&Window::title>("title", {.invalidation = measured});
    builder.property<&Window::open>("open", {.invalidation = measured, .flags = inspected});
    builder.property<&Window::closable>("closable", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&Window::movable>("movable", {.invalidation = Invalidation::kNone, .flags = inspected});
    builder.property<&Window::requestedX>("x", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
    builder.property<&Window::requestedY>("y", {.invalidation = Invalidation::kLayout, .flags = {.inspect = true}});
}

void Window::completeProperties(const PropertyReader& reader) {
    Linear::completeProperties(reader);

    const bool movedX = reader.has("x");
    const bool movedY = reader.has("y");
    if (!movedX && !movedY) {
        return;
    }

    // A coordinate given alone keeps the other one where the window is.
    if (designPosition) {
        if (!movedX) {
            requestedX = designPosition->x;
        }

        if (!movedY) {
            requestedY = designPosition->y;
        }
    }

    position.reset();
}

math::Insets Window::getPadding(Context& context) const {
    const math::Insets own = Linear::getPadding(context);
    const math::Insets image = Surfaces::getPadding(context, Theme::Surface::Window);
    const float panel = own == math::Insets{} ? context.getMetric(Theme::Metric::PanelPadding) : 0.0F;
    return {own.left + image.left + panel, own.top + panel, own.right + image.right + panel, own.bottom + image.bottom + panel};
}

math::Vec2 Window::measureContent(LayoutContext&, const Constraints&) {
    return {};
}

// A window places itself and its children while it renders, so the pass of its parent only keeps whether it was forced.
void Window::arrangeContent(LayoutContext& layout, const math::Rect&) {
    forcedLayout = forcedLayout || layout.isForced();
}

math::Vec2 Window::getSize(LayoutContext& layout) {
    Context& context = layout.getContext();
    const math::Rect safe = context.getBackend().getSafeRect();
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    const float width = std::min(getCommon().width.value_or(Linear::measureContent(layout, Constraints::forWidth(safe.width)).x), safe.width);
    const float height = std::min(getCommon().height.value_or(header + Linear::measureContent(layout, Constraints::forWidth(width)).y), safe.height);
    return {width, height};
}

void Window::render(Context& context, const math::Rect&) {
    if (!open) {
        return;
    }

    LayoutContext layout(context, std::exchange(forcedLayout, false));

    // The window starts where the app asked or in the middle of the safe area, and stays inside the safe area at every scale of the UI, but for the part of its body below the title bar that may leave the bottom.
    const math::Vec2 size = getSize(layout);
    const math::Rect safe = context.getBackend().getSafeRect();
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    const math::Vec2 centered = safe.getCenter() - size * 0.5F;
    const math::Vec2 requested = context.toUi({requestedX.value_or(0.0F), requestedY.value_or(0.0F)});
    const math::Vec2 start = position.value_or(math::Vec2{requestedX ? requested.x : centered.x, requestedY ? requested.y : centered.y});
    position = math::Vec2{std::clamp(start.x, safe.x, std::max(safe.x, safe.getRight() - size.x)), std::clamp(start.y, safe.y, std::max(safe.y, safe.getBottom() - header))};
    designPosition = context.toDesign(*position);
    const math::Vec2 placed = *position - math::Vec2{0.0F, context.getBackend().getKeyboardOffset()};
    setBounds({placed.x, placed.y, size.x, size.y}, {position->x, position->y, size.x, size.y});

    ImGui::SetNextWindowPos(ImGuiConverter::toImVec2(placed));
    ImGui::SetNextWindowSize(ImGuiConverter::toImVec2(size));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoFocusOnAppearing;
    // The window takes its name from the items of the node, so a window that its GUI builds again stays the same ImGui window.
    std::array<char, kNameSize> name{};
    std::format_to_n(name.data(), name.size() - 1, "##window{}", ImGui::GetID("##window"));
    const bool shown = ImGui::Begin(name.data(), nullptr, flags);
    ImGui::PopStyleVar(2);

    if (shown) {
        // The window takes the pointer in its own window under its children, and a press on it brings it to the front, as a press on a window of the system does.
        const math::Rect frame{placed.x, placed.y, size.x, size.y};
        context.blockPointer(frame);
        if (getPointerState().isOver() && context.getBackend().getPointer().hasAnyBegun()) {
            ImGui::FocusWindow(ImGui::GetCurrentWindow());
        }

        // The paint of the window plays inside its own window under its children, and what its painter places after them plays over them.
        context.pushPlainReshape();
        playPaint(context, true);
        drawTitle(context, {frame.x, frame.y, frame.width, header});

        // The children lie in the coordinates of the layout, which the translation of the context moves to the screen as they draw.
        const math::Rect content{frame.x, frame.y + header, frame.width, std::max(0.0F, frame.height - header)};
        Linear::arrangeContent(layout, content.translated(-context.getTranslation()));
        drawClipped(context, content);

        if (open && closable && context.getFocus().answerCancel(ImGui::GetCurrentWindow())) {
            close(context);
        }

        playPaint(context, false);
        context.popReshape();
    }

    ImGui::End();
}

// An image of the title bar caps the window, so the body starts behind the middle of the bar and no corner of it shows around the ends of the bar.
void Window::paint(PaintContext& paintContext, Painter& painter) {
    if (!open) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect& frame = paintContext.getBounds();
    const float header = context.getMetric(Theme::Metric::WindowTitleHeight);
    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    const float cap = context.getSurface(Theme::Surface::TitleBar) != nullptr ? std::min(header * 0.5F, frame.height) : 0.0F;
    const math::Rect body{frame.x, frame.y + cap, frame.width, frame.height - cap};
    Surfaces::drawShadow(painter, context, frame, radius, kShadowLift);
    Surfaces::draw(painter, context, Theme::Surface::Window, body, context.getColor(Theme::Color::Panel), context.getColor(Theme::Color::Border), radius);
    paintTitle(painter, context, {frame.x, frame.y, frame.width, header});
}

// The close button follows the pointer over the bar, and a theme without an image of it gets a cross on a fill that shows under the pointer.
void Window::paintHighlight(PaintContext& paintContext, Painter& painter) {
    if (!open || !closable) {
        return;
    }

    Context& context = paintContext.getContext();
    const math::Rect& frame = paintContext.getBounds();
    const math::Rect cross = getCloseArea(context, {frame.x, frame.y, frame.width, context.getMetric(Theme::Metric::WindowTitleHeight)});
    if (Widgets::closeImage(painter, context, cross, closeState)) {
        return;
    }

    const bool hovering = closeState.has(InteractionState::State::Hovered);
    if (hovering) {
        Surfaces::fill(painter, cross, context.getColor(Theme::Color::Hover), context.getMetric(Theme::Metric::ControlRadius));
    }

    Widgets::cross(painter, cross.getCenter(), cross.width * 0.2F, context.getMetric(Theme::Metric::StrokeWidth), context.getColor(hovering ? Theme::Color::DangerText : Theme::Color::TextMuted));
}

// The close button stands at the end of the bar inside the padding of the image of the title bar, so it keeps clear of the rounded end of the bar.
math::Rect Window::getCloseArea(Context& context, const math::Rect& bar) const {
    const math::Rect inside = bar.inset(Surfaces::getPadding(context, Theme::Surface::TitleBar));
    const float side = closable ? inside.height : 0.0F;
    return context.mirror({inside.getRight() - side, inside.y, side, side}, bar).expanded(-side * 0.15F);
}

math::Rect Window::getGrip(Context& context, const math::Rect& bar) const {
    const math::Insets barPadding = Surfaces::getPadding(context, Theme::Surface::TitleBar);
    const float end = closable ? bar.inset(barPadding).height + barPadding.right : 0.0F;
    return context.mirror({bar.x, bar.y, bar.width - end, bar.height}, bar);
}

// An image of the title bar covers the whole bar, and the flat bar fills the top of the window inside its border, with its top corners parallel to the corners of the window. The close button, which follows the pointer, lies over the bar.
void Window::paintTitle(Painter& painter, Context& context, const math::Rect& bar) const {
    if (const Theme::Image* image = context.getSurface(Theme::Surface::TitleBar)) {
        Surfaces::drawNineSlice(painter, context, *image, bar, context.getColor(Theme::Color::Raised));
    } else {
        const float border = context.getMetric(Theme::Metric::BorderWidth);
        const math::Rect fill = math::Rect::fromMinMax({bar.x + border, bar.y + border}, {bar.getRight() - border, bar.getBottom()});
        Surfaces::fill(painter, fill, context.getColor(Theme::Color::Raised), Surfaces::getInnerRadius(context.getMetric(Theme::Metric::PanelRadius), border), ImDrawFlags_RoundTop);
        Widgets::line(painter, {bar.x, bar.getBottom()}, {bar.getRight(), bar.getBottom()}, border, context.getColor(Theme::Color::Border));
    }

    const math::Rect text = getGrip(context, bar).inset(Surfaces::getPadding(context, Theme::Surface::TitleBar));
    const float inset = context.getMetric(Theme::Metric::ControlPaddingX);
    Typography::drawAligned(painter, context, Theme::Font::Button, {text.x + inset, text.y, std::max(0.0F, text.width - inset * 2.0F), text.height}, context.getColor(Theme::Color::Text), context.getText(title), Alignment::Start);
    painter.drawLayer(PaintLayer::Highlight);
}

void Window::drawTitle(Context& context, const math::Rect& bar) {
    if (closable) {
        const Widgets::Interaction state = Widgets::interact(context, getCloseArea(context, bar), context.getMetric(Theme::Metric::ControlRadius), "##close");
        closeState = state.state;
        if (state.clicked) {
            close(context);
        }
    }

    const math::Rect grip = getGrip(context, bar);
    if (!movable) {
        return;
    }

    // The title bar moves the window while the pointer holds it, and the new place is reported once it lets go.
    const Widgets::Interaction drag = Widgets::drag(context, grip, 0.0F, "##title", ImGuiButtonFlags_NoNavFocus);
    const std::optional<PointerState::Press>& press = getPointerState().getPress();
    if (drag.isPressed() && press) {
        if (!dragging) {
            grabbed = *position - press->position;
        }

        position = press->position + grabbed;
        dragging = true;
        ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    } else if (std::exchange(dragging, false)) {
        // The place the person dragged the window to becomes the place it reads back as, so its properties put it there again.
        const math::Vec2 moved = context.toDesign(*position);
        requestedX = moved.x;
        requestedY = moved.y;
        context.emit(*this, Moved{.x = moved.x, .y = moved.y});
    }
}

void Window::close(Context& context) {
    open = false;
    invalidatePaint();
    context.emit(*this, Closed{});
}

bool Window::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Dialog;
    element.label.assign(context.getText(title));
    return open;
}

} // namespace haylen::ui
