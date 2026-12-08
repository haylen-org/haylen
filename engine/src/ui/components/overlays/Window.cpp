#include "ui/components/overlays/Window.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <utility>

#include <imgui.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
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
    setBounds({placed.x, placed.y, size.x, size.y});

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
        context.pushPlainReshape();
        const math::Rect frame{placed.x, placed.y, size.x, size.y};

        // An image of the title bar caps the window, so the body starts behind the middle of the bar and no corner of it shows around the ends of the bar.
        const float cap = context.getSurface(Theme::Surface::TitleBar) != nullptr ? std::min(header * 0.5F, frame.height) : 0.0F;
        const math::Rect body{frame.x, frame.y + cap, frame.width, frame.height - cap};
        Surfaces::drawShadow(context, frame, context.getMetric(Theme::Metric::PanelRadius), kShadowLift);
        Surfaces::draw(context, Theme::Surface::Window, body, context.getColor(Theme::Color::Panel), context.getColor(Theme::Color::Border), context.getMetric(Theme::Metric::PanelRadius));
        drawTitle(context, {frame.x, frame.y, frame.width, header});

        // The children lie in the coordinates of the layout, which the translation of the context moves to the screen as they draw.
        const math::Rect content{frame.x, frame.y + header, frame.width, std::max(0.0F, frame.height - header)};
        Linear::arrangeContent(layout, content.translated(-context.getTranslation()));
        Linear::render(context, content);

        if (open && closable && context.getFocus().answerCancel(ImGui::GetCurrentWindow())) {
            close(context);
        }

        context.popReshape();
    }

    ImGui::End();
}

// The close button stands at the end of the bar inside the padding of the image of the title bar, so it keeps clear of the rounded end of the bar.
void Window::drawTitle(Context& context, const math::Rect& bar) {
    const float radius = context.getMetric(Theme::Metric::ControlRadius);
    const math::Insets barPadding = Surfaces::getPadding(context, Theme::Surface::TitleBar);
    const math::Rect inside = bar.inset(barPadding);
    const float side = closable ? inside.height : 0.0F;
    const float end = closable ? side + barPadding.right : 0.0F;
    const math::Rect grip = context.mirror({bar.x, bar.y, bar.width - end, bar.height}, bar);

    // An image of the title bar covers the whole bar, and the flat bar fills the top of the window inside its border, with its top corners parallel to the corners of the window.
    if (const Theme::Image* image = context.getSurface(Theme::Surface::TitleBar)) {
        Surfaces::drawNineSlice(context, *image, bar, context.getColor(Theme::Color::Raised));
    } else {
        const float border = context.getMetric(Theme::Metric::BorderWidth);
        const math::Rect fill = math::Rect::fromMinMax({bar.x + border, bar.y + border}, {bar.getRight() - border, bar.getBottom()});
        Surfaces::fill(context, fill, context.getColor(Theme::Color::Raised), Surfaces::getInnerRadius(context.getMetric(Theme::Metric::PanelRadius), border), ImDrawFlags_RoundTop);
        Widgets::line(context, {bar.x, bar.getBottom()}, {bar.getRight(), bar.getBottom()}, border, context.getColor(Theme::Color::Border));
    }

    const math::Rect text = grip.inset(Surfaces::getPadding(context, Theme::Surface::TitleBar));
    const float inset = context.getMetric(Theme::Metric::ControlPaddingX);
    Typography::drawAligned(context, Theme::Font::Button, {text.x + inset, text.y, std::max(0.0F, text.width - inset * 2.0F), text.height}, context.getColor(Theme::Color::Text), context.getText(title), Alignment::Start);

    if (closable) {
        const math::Rect cross = context.mirror({inside.getRight() - side, inside.y, side, side}, bar).expanded(-side * 0.15F);
        const Widgets::Interaction state = Widgets::interact(context, cross, radius, "##close");
        if (!Widgets::closeImage(context, cross, state)) {
            if (state.isHovered()) {
                Surfaces::fill(context, cross, context.getColor(Theme::Color::Hover), radius);
            }

            Widgets::cross(context, cross.getCenter(), cross.width * 0.2F, context.getMetric(Theme::Metric::StrokeWidth), context.getColor(state.isHovered() ? Theme::Color::DangerText : Theme::Color::TextMuted));
        }

        if (state.clicked) {
            close(context);
        }
    }

    if (!movable) {
        return;
    }

    // The title bar moves the window while the pointer holds it, and the new place is reported once it lets go.
    const Widgets::Interaction drag = Widgets::interact(context, grip, 0.0F, "##title", ImGuiButtonFlags_NoNavFocus);
    if (drag.isPressed()) {
        context.keepDrag(ImGui::GetItemID());
        const ImVec2 delta = ImGui::GetIO().MouseDelta;
        position = *position + math::Vec2{delta.x, delta.y};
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
    context.emit(*this, Closed{});
}

bool Window::describeAccessibility(Context& context, platform::AccessibilityElement& element) const {
    element.role = platform::AccessibilityElement::Role::Dialog;
    element.label.assign(context.getText(title));
    return open;
}

} // namespace haylen::ui
