#include "debug/DebugWindow.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <string_view>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/Scrollbar.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"
#include "ui/ScrollArbiter.hpp"

namespace haylen::debug {

bool DebugWindow::begin(const char* title, bool* open, ui::Backend& backend, ui::Context& context, const math::Rect& initial) {
    pushStyle(backend);

    const math::Rect safe = backend.getSafeRect();
    ImGui::SetNextWindowPos({initial.x, initial.y}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize({initial.width, initial.height}, ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints({std::min(kMinimumWidth, safe.width), std::min(kMinimumHeight, safe.height)}, {safe.width, safe.height});
    const bool visible = ImGui::Begin(title, open, ImGuiWindowFlags_NoCollapse);

    ImGuiWindow& window = *ImGui::GetCurrentWindow();
    keepInside(window, safe);
    holdFinger(window, backend);
    ui::AccessibilityTree& tree = context.getAccessibility();
    if (tree.isEnabled()) {
        const math::Rect frame{window.Pos.x, window.Pos.y, window.Size.x, window.Size.y};
        tree.addElement(context, window.ID, frame, platform::AccessibilityElement::Role::Dialog, title);
    }

    return visible;
}

void DebugWindow::describeItem(ui::Context& context, ImGuiID id, std::string_view label) {
    ui::AccessibilityTree& tree = context.getAccessibility();
    if (!tree.isEnabled()) {
        return;
    }

    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    tree.addElement(context, id, math::Rect::fromMinMax({min.x, min.y}, {max.x, max.y}), platform::AccessibilityElement::Role::Text, label);
}

void DebugWindow::end(const ui::Backend& backend) {
    followFinger(*ImGui::GetCurrentWindow(), backend.getScrollArbiter().getDragSlop());
    ImGui::End();
    popStyle();
}

// The look replaces every color and metric that the theme of the app gives ImGui, and the scroll bar keeps the gap of the UI between the content and the bar, which spans the fewest points on any screen.
void DebugWindow::pushStyle(ui::Backend& backend) {
    for (const auto& [color, value] : kColors) {
        ImGui::PushStyleColor(color, value);
    }

    for (const auto& [variable, value] : kSizes) {
        ImGui::PushStyleVar(variable, value);
    }

    for (const auto& [variable, value] : kSpacings) {
        ImGui::PushStyleVar(variable, value);
    }

    const float padding = std::ceil(std::max(ui::Scrollbar::getGap(kScrollbarGap, backend.getPointsPerUnit()), kScrollbarInset));
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, kScrollbarSize + padding * 2.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarPadding, padding);

    const std::string_view font = ui::Backend::kDefaultFontName;
    ImGui::PushFont(backend.getFont(font), backend.getFontHeight(font, kTextSize));
}

void DebugWindow::popStyle() {
    ImGui::PopFont();
    ImGui::PopStyleVar(static_cast<int>(kSizes.size() + kSpacings.size()) + 2);
    ImGui::PopStyleColor(static_cast<int>(kColors.size()));
}

// A window that the player moved, or that a rotation or a smaller screen left outside the safe area, moves back inside it.
void DebugWindow::keepInside(ImGuiWindow& window, const math::Rect& safe) {
    const float x = std::clamp(window.Pos.x, safe.x, std::max(safe.x, safe.x + safe.width - window.Size.x));
    const float y = std::clamp(window.Pos.y, safe.y, std::max(safe.y, safe.y + safe.height - window.Size.y));
    if (x != window.Pos.x || y != window.Pos.y) {
        ImGui::SetWindowPos({x, y});
    }
}

// A finger keeps what it drags on purpose, the title bar, a resize grip or a scroll bar, while a finger that drags the content scrolls it instead of moving the window. Every other item lets go of a finger that travels, as the items of the UI do.
void DebugWindow::holdFinger(ImGuiWindow& window, ui::Backend& backend) {
    const ImGuiContext& state = *ImGui::GetCurrentContext();
    if (state.IO.MouseSource != ImGuiMouseSource_TouchScreen || state.ActiveId == 0 || state.ActiveIdWindow == nullptr || state.ActiveIdWindow->RootWindow != &window) {
        return;
    }

    // The press holds the place on the window where the finger landed, which moves along with the window.
    ImGuiWindow* holder = state.ActiveIdWindow;
    if (state.ActiveId == holder->MoveId) {
        const ImVec2 grabbed{window.Pos.x + state.ActiveIdClickOffset.x, window.Pos.y + state.ActiveIdClickOffset.y};
        if (window.TitleBarRect().Contains(grabbed)) {
            backend.keepDrag(state.ActiveId);
            return;
        }

        // ImGui moved the window by the first motion of the finger before the window began, so it goes back to where the press found it.
        const ImVec2 pressed{state.IO.MouseClickedPos[0].x - state.ActiveIdClickOffset.x, state.IO.MouseClickedPos[0].y - state.ActiveIdClickOffset.y};
        ImGui::ClearActiveID();
        ImGui::SetWindowPos(&window, pressed);
        return;
    }

    const bool scrollbar = state.ActiveId == ImGui::GetWindowScrollbarID(holder, ImGuiAxis_X) || state.ActiveId == ImGui::GetWindowScrollbarID(holder, ImGuiAxis_Y);
    bool grip = false;
    for (int corner = 0; corner < 4; ++corner) {
        grip = grip || state.ActiveId == ImGui::GetWindowResizeCornerID(&window, corner);
    }

    if (scrollbar || grip) {
        backend.keepDrag(state.ActiveId);
    }
}

// Once a finger that pressed the content travels past the slop and nothing holds it, the innermost area under it that scrolls follows it.
void DebugWindow::followFinger(ImGuiWindow& window, float slop) {
    const ImGuiContext& state = *ImGui::GetCurrentContext();
    const ImVec2 pressed = state.IO.MouseClickedPos[0];

    if (state.IO.MouseSource != ImGuiMouseSource_TouchScreen || !state.IO.MouseDown[0] || state.ActiveId != 0) {
        return;
    }

    if (!window.Rect().Contains(pressed) || window.TitleBarRect().Contains(pressed)) {
        return;
    }

    const ImVec2 travelled = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left, 0.0F);
    if (std::hypot(travelled.x, travelled.y) < slop) {
        return;
    }

    ImGuiWindow* area = state.HoveredWindow;
    while (area != nullptr && area != &window && area->ScrollMax.y <= 0.0F) {
        area = area->ParentWindow;
    }

    if (area == nullptr || area->RootWindow != &window) {
        return;
    }

    ImGui::SetScrollY(area, area->Scroll.y - state.IO.MouseDelta.y);
}

} // namespace haylen::debug
