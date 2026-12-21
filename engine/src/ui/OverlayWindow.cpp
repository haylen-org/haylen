#include "ui/OverlayWindow.hpp"

#include <array>
#include <cstdio>

#include <imgui_internal.h>

#include "haylen/ui/Context.hpp"
#include "haylen/ui/ImGuiConverter.hpp"

namespace haylen::ui {

void OverlayWindow::begin(Context& context, TargetId key, const math::Rect& frame, bool inputs) {
    const ImGuiID seed = ImGui::GetCurrentWindow()->IDStack.back();
    std::array<char, 32> name{};
    std::snprintf(name.data(), name.size(), "##haylen-overlay%08X", key);
    ImGui::SetNextWindowPos(ImGuiConverter::toImVec2(frame.getMin()));
    ImGui::SetNextWindowSize(ImGuiConverter::toImVec2(frame.getSize()));

    // The overlay scrolls its content itself, so Dear ImGui never scrolls the window.
    ImGui::SetNextWindowScroll({0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    if (!inputs) {
        flags |= ImGuiWindowFlags_NoInputs;
    }

    ImGui::Begin(name.data(), nullptr, flags);
    ImGui::PopStyleVar(2);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
    ImGui::PushOverrideID(seed);
    context.pushPlainReshape();
}

void OverlayWindow::end(Context& context) {
    context.popReshape();
    ImGui::PopID();
    ImGui::End();
}

} // namespace haylen::ui
