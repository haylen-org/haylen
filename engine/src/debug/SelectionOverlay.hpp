#pragma once

#include <imgui.h>

#include <array>
#include <optional>
#include <string>
#include <string_view>

#include "haylen/debug/Picking.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoPiece.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {
class Input;
}

namespace haylen::ui {
class Backend;
}

namespace haylen::debug {

class InspectorWindow;

// Draws the surface of the safe area that takes the presses that pick what the app draws, under the windows of the debug tools, in the debug layer of the UI, and the transform gizmo of the selection over it: the `graphics::Gizmo` of the engine seen through the frame of the selection, whose arrows, square and dot move it in its plane, whose ring turns it and whose handles and cube scale it along its own axes, with W, E and R or the bar of modes at the top of the safe area to switch between them and T for the axes of the selection or of its parent. A drag of a handle sets the position, the rotation and the scale of the root `selected` of the inspector through `InspectorWindow::apply`, the path of every edit of the inspector. Mouse and fingers drive it alike, since the UI hands both to ImGui, with the wider reach of the gizmo for a finger.
class SelectionOverlay final {
  public:
    static constexpr std::string_view kWindowName = "##selection";

    // The size of the gizmo and the reach of its handles for the mouse and a finger, in points of the UI, and the width of the outline of the selection.
    static constexpr float kGizmoSize = 72.0F;
    static constexpr float kHitRadius = 8.0F;
    static constexpr float kTouchHitRadius = 22.0F;
    static constexpr float kLineWidth = 2.0F;

    // The height of the buttons of the bar of modes and its gap from the top of the safe area, in points of the UI.
    static constexpr float kBarHeight = 34.0F;
    static constexpr float kBarGap = 12.0F;

    // The points along a ring that its outline joins.
    static constexpr int kRingSegments = 48;

    // The colors of the outline of the selection and of the bar of modes, which match the debug theme.
    static constexpr ImVec4 kAccentColor{0.48F, 0.74F, 1.0F, 1.0F};
    static constexpr ImVec4 kTextColor{0.91F, 0.94F, 1.0F, 1.0F};
    static constexpr ImVec4 kBackgroundColor{0.043F, 0.059F, 0.094F, 0.9F};

    SelectionOverlay();

    // Draws the surface and the gizmo of the selection where it drew in this frame, follows the keys of the modes, and turns a press on the surface outside the gizmo into a pick of the next frame.
    void draw(Picking& picking, InspectorWindow& inspector, ui::Backend& backend, const input::Input& devices);

    // The gizmo of the selection, whose mode and space the bar and the keys change.
    [[nodiscard]] graphics::Gizmo& getGizmo() noexcept {
        return gizmo;
    }

    [[nodiscard]] static const char* getModeLabel(graphics::GizmoMode mode) noexcept;

  private:
    // The view of the plane of the selection, whose units are the design units of the screen, through its frame over the visible area.
    [[nodiscard]] static std::optional<graphics::GizmoView> getView(const Picking::Placement& placement, ui::Backend& backend);

    // The position, rotation and scale of the selection as a transform of the plane, or nothing for a scale of 0, which the gizmo cannot take.
    [[nodiscard]] static std::optional<math::Transform3D> getTransform(const Picking::Placement& placement) noexcept;

    // Follows the press of the surface, where a press on a handle drags it and a press elsewhere picks, and returns whether a drag changed the selection.
    bool follow(Picking& picking, const graphics::GizmoView* view, ui::Backend& backend);

    // Sets the parts of the selection that the mode of the gizmo changes.
    void apply(InspectorWindow& inspector);
    void set(InspectorWindow& inspector, std::string_view key, float value);

    void drawModes(const math::Rect& safe);
    static void drawPiece(ImDrawList& list, const graphics::GizmoView& view, const graphics::GizmoPiece& piece, ui::Backend& backend);
    [[nodiscard]] static std::optional<ImVec2> toScreen(const graphics::GizmoView& view, ui::Backend& backend, const math::Mat4& transform, math::Vec3 point);

    graphics::Gizmo gizmo;
    bool dragging = false;

    // The path of an edit and the text of its value, which keep their storage from edit to edit.
    std::array<std::string, 2> path{"selected", ""};
    std::string text;
};

} // namespace haylen::debug
