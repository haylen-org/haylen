#include "ui/components/DragAndDrop.hpp"

#include <algorithm>
#include <optional>

#include <imgui_internal.h>

#include "haylen/core/Json.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/ImGuiConverter.hpp"
#include "haylen/ui/paint/DrawList.hpp"
#include "haylen/ui/paint/Painter.hpp"

namespace haylen::ui {

DragAndDrop::Result DragAndDrop::handle(Context& context, const Component& component, std::string_view entry, std::string_view image, ImGuiID part, const math::Rect& bounds, bool carries) {
    Result result;
    const ImGuiContext& state = *GImGui;
    const ImGuiID item = part;

    // A drag carries the node and the entry it left, and shows its picture under the pointer. A finger picks the entry up only after it held it for a long press, since a finger that moves at once scrolls the area around it.
    const std::optional<PointerState::Press>& press = component.getPointerState().getPress();
    const bool held = press && press->isHeld() && press->part == part && press->won == GestureArena::Gesture::DragSource;
    if (held && ImGui::BeginDragDropSource(ImGuiDragDropFlags_SourceExtern)) {
        // The payload stays the same through the drag, so only its first frame writes it, and the others keep it fresh for the targets.
        if (state.DragDropPayload.DataFrameCount == -1) {
            const std::string payload = core::Json{{"source", component.getId()}, {"item", entry}}.dump();
            ImGui::SetDragDropPayload(kPayload, payload.data(), payload.size(), ImGuiCond_Once);
        } else {
            ImGui::SetDragDropPayload(kPayload, nullptr, 0, ImGuiCond_Once);
        }

        // The picture draws in the window of the drag, which keeps its look whatever the transforms of the nodes around the entry.
        const float side = std::min(bounds.width, bounds.height);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        if (!image.empty()) {
            DrawList& list = context.getFrameDrawList();
            Painter painter(list);
            painter.drawImage(context.getImage(image, {side, side}), {origin.x, origin.y, side, side});
            context.pushPlainReshape();
            context.play(list);
            context.popReshape();
        }

        ImGui::Dummy({side, side});
        ImGui::EndDragDropSource();
        result.dragged = true;
    }

    if (ImGui::BeginDragDropTargetCustom(ImGuiConverter::toImRect(bounds), item)) {
        if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kPayload, ImGuiDragDropFlags_AcceptBeforeDelivery | ImGuiDragDropFlags_AcceptNoDrawDefaultRect)) {
            result.hovering = true;
            if (payload->IsDelivery()) {
                const core::Json dropped = core::Json::parse(std::string_view(static_cast<const char*>(payload->Data), static_cast<std::size_t>(payload->DataSize)));
                result.dropped = std::pair{dropped.at("source").get<std::string>(), dropped.at("item").get<std::string>()};
            }
        }

        ImGui::EndDragDropTarget();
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
