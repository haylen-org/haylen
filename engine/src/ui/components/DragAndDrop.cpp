#include "ui/components/DragAndDrop.hpp"

#include <algorithm>
#include <optional>

#include <imgui_internal.h>

#include "haylen/ui/Backend.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

DragAndDrop::Result DragAndDrop::handle(Context& context, const Component& component, std::string_view entry, std::string_view image, ImGuiID part, const math::Rect& bounds, bool carries) {
    Result result;
    const ImGuiContext& state = *GImGui;
    const ImGuiID item = part;

    // A drag carries the node and the entry it left while the press of the entry holds it, and shows its picture by the pointer. A finger picks the entry up only after it held it for a long press, since a finger that moves at once scrolls the area around it.
    const std::optional<PointerState::Press>& press = component.getPointerState().getPress();
    const bool dragging = press && press->part == part && press->won == GestureArena::Gesture::DragSource && !press->cancelled;
    if (dragging && press->down) {
        context.holdDrag(component.getId(), entry, press->position);
        context.carryItem();
        drawPicture(context, image, bounds);
        result.dragged = true;
    } else if (dragging) {
        context.releaseDrag(press->position);
    }

    // A target under the pointer takes the drag that the pointer let go of over it.
    const Context::PointerDrag* drag = context.getPointerDrag();
    if (drag != nullptr && component.getPointerState().isOver() && bounds.contains(drag->position)) {
        result.hovering = true;
        if (drag->released && !drag->delivered) {
            result.dropped = std::pair{drag->source, drag->item};
            context.takeDrop();
        }
    }

    // Accept picks the focused entry up, and accept on another entry drops it there. Accept on the carried entry puts it back.
    FocusNavigator& focus = context.getFocus();
    const std::optional<FocusNavigator::Carry>& carried = focus.getCarried();
    result.hovering = result.hovering || (carried && state.NavId == item);
    if (item == 0 || state.NavActivatePressedId != item || !carries) {
        return result;
    }

    if (!carried) {
        focus.carry({.source = component.getId(), .item = std::string(entry), .image = std::string(image)});
        result.picked = true;
        return result;
    }

    if (carried->source != component.getId() || carried->item != entry) {
        result.dropped = std::pair{carried->source, carried->item};
    }

    focus.dropCarried();
    return result;
}

// The picture draws in a tooltip window by the pointer, on a panel that lets what lies under it show through, which keeps its look whatever the transforms of the nodes around the entry.
void DragAndDrop::drawPicture(Context& context, std::string_view image, const math::Rect& bounds) {
    context.getBackend().placeDragTooltip();
    const ImGuiStyle& style = ImGui::GetStyle();
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.0F, 0.0F, 0.0F, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_PopupBorderSize, 0.0F);
    const bool shown = ImGui::BeginTooltipEx(ImGuiTooltipFlags_OverridePrevious, ImGuiWindowFlags_None);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    if (!shown) {
        return;
    }

    const float side = std::min(bounds.width, bounds.height);
    const ImVec2 position = ImGui::GetWindowPos();
    const ImVec2 size = ImGui::GetWindowSize();
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const math::Color panel = context.getColor(Theme::Color::Raised);
    const float radius = context.getMetric(Theme::Metric::PanelRadius);
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    painter.drawShape({
        .bounds = {position.x, position.y, size.x, size.y},
        .radii = {radius, radius, radius, radius},
        .color = panel.withAlpha(panel.a * kPictureBackgroundAlpha),
        .borderWidth = style.PopupBorderSize,
        .borderColor = context.getColor(Theme::Color::Border),
    });

    if (!image.empty()) {
        painter.drawImage(context.getImage(image, {side, side}), {origin.x, origin.y, side, side});
    }

    context.pushPlainReshape();
    context.play(list);
    context.popReshape();
    ImGui::Dummy({side, side});
    ImGui::EndTooltip();
}

void DragAndDrop::drawCarried(Context& context, ImGuiID item, const math::Rect& bounds) {
    const std::optional<FocusNavigator::Carry>& carried = context.getFocus().getCarried();
    if (!carried || carried->image.empty() || GImGui->NavId != item) {
        return;
    }

    const float side = std::min(bounds.width, bounds.height) * 0.6F;
    DrawList& list = context.getFrameDrawList();
    Painter painter(list);
    painter.drawImage(context.getImage(carried->image, {side, side}), {bounds.getRight() - side * 0.75F, bounds.y - side * 0.25F, side, side}, math::Color::white().withAlpha(0.85F));
    context.play(list);
}

void DragAndDrop::dropCarriedFrom(Context& context, const Component& component) {
    FocusNavigator& focus = context.getFocus();
    if (focus.getCarried() && focus.getCarried()->source == component.getId()) {
        focus.dropCarried();
    }
}

} // namespace haylen::ui
