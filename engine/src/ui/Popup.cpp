#include "ui/Popup.hpp"

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <optional>

#include <imgui_internal.h>

#include "haylen/math/Insets.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/Surfaces.hpp"
#include "haylen/ui/layout/LayoutContext.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ScrollFade.hpp"

namespace haylen::ui {

std::optional<math::Rect> Popup::begin(Context& context, const char* name, float contentPadding, math::Vec2 content, const math::Rect& anchor, float minimumWidth) {
    // A popup is as tall as its content up to the room on its side of the anchor, inside the margins ImGui keeps around popups and above the on-screen keyboard, and the content of a taller one scrolls, which is known before the popup opens, so its size never changes back and forth.
    const bool rightToLeft = context.isRightToLeft();
    const Backend& backend = context.getBackend();
    const math::Rect display = backend.getLiftedDisplayRect();
    const float margin = ImGui::GetStyle().DisplaySafeAreaPadding.y;
    padding = contentPadding;
    const float needed = content.y + padding * 2.0F;
    const float bottom = std::min(display.getBottom(), backend.getKeyboardTop().value_or(display.getBottom()));
    const float roomBelow = bottom - margin - anchor.getBottom() - kAnchorGap;
    const float roomAbove = anchor.y - kAnchorGap - display.y - margin;
    const bool below = needed <= roomBelow || roomBelow >= roomAbove;
    const float limit = std::max(0.0F, below ? roomBelow : roomAbove);

    overflowing = needed > limit;

    const ImVec2 position{rightToLeft ? anchor.getRight() : anchor.x, below ? anchor.getBottom() + kAnchorGap : anchor.y - kAnchorGap};
    const ImVec2 pivot{rightToLeft ? 1.0F : 0.0F, below ? 0.0F : 1.0F};
    ImGui::SetNextWindowPos(position, ImGuiCond_Always, pivot);
    ImGui::SetNextWindowSizeConstraints({std::max(minimumWidth, anchor.width), 0.0F}, {FLT_MAX, limit});
    ImGui::SetNextWindowContentSize({std::ceil(content.x), content.y});

    // The window takes the size of its content, which the popup scrolls itself, so Dear ImGui never scrolls the window.
    ImGui::SetNextWindowScroll({0.0F, 0.0F});
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {padding, padding});
    const bool open = ImGui::BeginPopup(name, ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();

    if (!open) {
        return std::nullopt;
    }

    context.pushPlainReshape();

    const ImGuiWindow& window = *ImGui::GetCurrentWindow();
    frame = {window.Pos.x, window.Pos.y, window.Size.x, window.Size.y};
    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    Surfaces::drawShadow(painter, context, frame, radius);
    Surfaces::draw(painter, context, Theme::Surface::Menu, frame, context.getColor(Theme::Color::Raised), context.getColor(Theme::Color::Border), radius);
    context.play(list);

    // The content draws moved by the offset of the popup inside its frame, and fades out along the edges of the frame where more of it continues, as the content of the other areas that scroll does.
    const double shown = overflowing ? std::clamp(scroll.getOffset(), 0.0, scroll.getMaximum()) : 0.0;
    const ImVec2 start = ImGui::GetCursorScreenPos();
    const LayoutContext layout(context);
    contentStart = {start.x, start.y};
    box = {start.x, start.y - layout.roundY(static_cast<float>(shown)), content.x, content.y};
    firstTarget = context.getFocus().getTargetCount();
    context.pushClip(frame);
    faded = overflowing && ScrollFade::begin(context, frame.inset(Surfaces::getFrame(context, Theme::Surface::Menu)), false, shown, scroll.getMaximum() - shown);
    return box;
}

// The popup takes the wheel and the finger while the pointer lies over its frame, where the node that draws it says so or where Dear ImGui finds its window, such as over the padding around the content, and the focus that lands on a control in it brings the control into view.
void Popup::end(Context& context) {
    if (faded) {
        ScrollFade::end(context);
    }

    context.popClip();
    if (overflowing) {
        const double reach = std::max(0.0F, box.height + padding * 2.0F - frame.height);
        const Component* node = context.getDrawingNode();
        const std::optional<math::Vec2> pointer = context.getBackend().getPointer().getPosition();
        const bool overNode = node != nullptr && node->getPointerState().isOver() && pointer && frame.contains(*pointer);
        const bool hovered = overNode || ImGui::IsWindowHovered(ImGuiHoveredFlags_ChildWindows | ImGuiHoveredFlags_AllowWhenBlockedByActiveItem);
        const double offset = scroll.update(context, ImGui::GetCurrentWindow()->ID, frame, reach, frame.height, hovered, std::nullopt);
        if (const std::optional<double> revealed = context.getFocus().revealIn(firstTarget, frame.inset(math::Insets::uniform(padding)), false, offset, reach)) {
            scroll.jumpTo(*revealed);
        }
    }

    ImGui::SetCursorScreenPos(ImGuiConverter::toImVec2(contentStart));
    ImGui::Dummy(ImGuiConverter::toImVec2(box.getSize()));
    context.popReshape();
    ImGui::EndPopup();
}

} // namespace haylen::ui
