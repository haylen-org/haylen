#pragma once

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "debug/SelectionSurface.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/debug/Picking.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoMode.hpp"
#include "haylen/graphics/GizmoPiece.hpp"
#include "haylen/graphics/GizmoView.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::input {
class Input;
}

namespace haylen::ui {
class Backend;
class Gui;
class Ui;
} // namespace haylen::ui

namespace haylen::debug {

class InspectorWindow;

// The pick on the screen: a GUI of the debug tools in the theme `debug` that covers the safe area under their windows, whose `SelectionSurface` takes the presses that pick what the app draws, and the transform gizmo of the selection on it: the `graphics::Gizmo` of the engine, seen through the frame of a selection of 2D, whose arrows, square and dot move it in its plane, whose ring turns it and whose handles and cube scale it along its own axes, or through the camera of the view that draws a selection of 3D, which it moves, turns and scales along every axis, with W, E and R or the bar of modes at the top of the safe area to switch between them and T or the button of the bar for the axes of the selection or of the world. A drag of a handle sets the position, the rotation and the scale of a selection of 2D through `InspectorWindow::apply`, the path of every edit of the inspector, and moves a selection of 3D through what offered it to the pick, while one that nothing moves shows its box without the gizmo and the line of the inspector says why. Mouse and fingers drive it alike through the gesture arena of the UI, with the wider reach of the gizmo for a finger. While the surface holds the focus, the directions of the keys, the gamepad and the remote move an aim that accept picks under, and once a selection shows, Q or the west button picks a handle of the gizmo, which the directions then steer until accept goes back to the aim.
class SelectionOverlay final {
  public:
    // The size of the gizmo and the reach of its handles for the mouse and a finger, in points of the UI, and the width of the outline of the selection.
    static constexpr float kGizmoSize = 72.0F;
    static constexpr float kHitRadius = 8.0F;
    static constexpr float kTouchHitRadius = 22.0F;
    static constexpr float kLineWidth = 2.0F;

    // The gap of the bar of modes from the top of the safe area, in points of the UI.
    static constexpr float kBarGap = 12.0F;

    // What the line of the inspector says of a selection of 3D that nothing moves.
    static constexpr std::string_view kFixedText = "The gizmo cannot move the selection, since the source of picks that places it moves nothing. Give the source a \"move\" function.";

    // The points along a ring that its outline joins.
    static constexpr int kRingSegments = 48;

    // The radius of the aim of the keys and the gamepad and its speed at a full tilt, in points of the UI and points per second.
    static constexpr float kAimRadius = 10.0F;
    static constexpr float kAimSpeed = 480.0F;

    // The color of the outline of the selection, which matches the accent of the debug theme.
    static constexpr math::Color kAccentColor{.r = 0.48F, .g = 0.74F, .b = 1.0F, .a = 1.0F};

    // The ids of the nodes of the GUI of the pick.
    static constexpr std::string_view kSurfaceId = "surface";
    static constexpr std::string_view kBarId = "bar";
    static constexpr std::string_view kModesId = "modes";
    static constexpr std::string_view kSpaceId = "space";

    SelectionOverlay();

    // Follows what the surface heard of the pointers since it last drew, the bar of modes, the keys of the modes and, while the surface holds the focus, the aim and the steering of the keys and the gamepad over the time of the frame in seconds, turns a press on the surface outside the gizmo or an accept at the aim into a pick of the next frame, and shows the GUI of the pick with the outline and the gizmo of the selection in the debug layer of the UI, under the windows of the debug tools. The debug plugin calls it before the UI draws its GUIs.
    void show(Picking& picking, InspectorWindow& inspector, ui::Ui& ui, const input::Input& devices, float deltaTime);

  private:
    // Creates the GUI of the pick, with the kind of its surface, the first time it shows.
    void create(ui::Ui& ui);
    [[nodiscard]] core::Json buildTree() const;

    // Takes the modes and the space that the bar picked, which a drag that runs leaves as they are.
    void hearBar();

    // The view of the plane of the selection, whose units are the design units of the screen, through its frame over the visible area.
    [[nodiscard]] static std::optional<graphics::GizmoView> getView(const Picking::Placement& placement, ui::Backend& backend);

    // The view of the camera of the view that draws a selection of 3D.
    [[nodiscard]] static graphics::GizmoView getView(const Picking::Placement3D& placement);

    // The position, rotation and scale of the selection as a transform of the plane, or nothing for a scale of 0, which the gizmo cannot take.
    [[nodiscard]] static std::optional<math::Transform3D> getTransform(const Picking::Placement& placement) noexcept;

    // The transform of a selection of 3D in the world, or nothing for a scale of 0 or a matrix that is not affine, which the gizmo cannot take.
    [[nodiscard]] static std::optional<math::Transform3D> getTransform(const Picking::Placement3D& placement);

    // Gives the gizmo the axes of a selection of 2D, which lies on a plane, or of 3D, and its size and reach in the design units of the screen.
    void setUp(bool flat, ui::Backend& backend);

    // Follows the press of the surface, where a press on a handle drags it and a press elsewhere picks, and returns whether a drag changed the selection.
    bool follow(Picking& picking, const graphics::GizmoView* view, const input::Input& devices, ui::Backend& backend);

    // Whether the pointer of a press reported its place since the window last changed.
    [[nodiscard]] static bool isReported(const ui::PointerState::Press& press, const input::Input& devices) noexcept;

    // Moves the aim or steers the picked handle while the surface holds the focus, and returns whether the handle changed the selection.
    bool steer(Picking& picking, const graphics::GizmoView* view, const graphics::Gizmo::Input& keys, bool accept, ui::Backend& backend, float deltaTime);
    void leaveKeys();
    [[nodiscard]] static bool isAccept(const input::Input& devices) noexcept;
    [[nodiscard]] static float getDesignPerPoint(ui::Backend& backend);

    // Sets the parts of the selection that the mode of the gizmo changes, or moves a selection of 3D in the space of its parent.
    void apply(InspectorWindow& inspector);
    void move(Picking& picking, InspectorWindow& inspector) const;
    void set(InspectorWindow& inspector, std::string_view key, float value);

    // Says once for each selection of 3D that nothing moves why it shows no gizmo, until another selection takes its place.
    void explain(const Picking& picking, InspectorWindow& inspector);

    // Hands the surface the outline of the selection and the pieces of the gizmo, and the bar the mode and the space that show.
    void markOutline(const Picking::Placement& placement, ui::Backend& backend);
    void markBox(const Picking::Placement3D& placement, ui::Backend& backend);
    void markGizmo(const graphics::GizmoView& view, ui::Backend& backend);
    void markAim(ui::Backend& backend);
    void markPiece(const graphics::GizmoView& view, const graphics::GizmoPiece& piece, ui::Backend& backend);
    void showBar(bool visible);

    [[nodiscard]] static std::optional<math::Vec2> toScreen(const graphics::GizmoView& view, ui::Backend& backend, const math::Mat4& transform, math::Vec3 point);
    [[nodiscard]] static std::string_view getModeLabel(graphics::GizmoMode mode) noexcept;
    [[nodiscard]] static std::string_view getSpaceLabel(graphics::Gizmo::Space space) noexcept;

    graphics::Gizmo gizmo;
    bool dragging = false;

    // Whether the gizmo takes the axes of a selection of 2D.
    bool flat = true;

    // The aim of the keys and the gamepad in the design units of the screen while the surface holds the focus, and whether the directions steer a handle instead of the aim.
    std::optional<math::Vec2> aim;
    bool steeringHandles = false;

    std::shared_ptr<ui::Gui> gui;
    SelectionSurface* surface = nullptr;
    SelectionSurface::Marks marks;

    // The selection whose missing gizmo the line of the inspector explains.
    std::optional<Picking::Tag> explained;

    // What the bar shows, which it changes only when the gizmo or the selection changes.
    graphics::GizmoMode shownMode = graphics::GizmoMode::Move;
    graphics::Gizmo::Space shownSpace = graphics::Gizmo::Space::World;
    bool barShown = false;

    // The path of an edit and the text of its value, which keep their storage from edit to edit.
    std::array<std::string, 2> path{"selected", ""};
    std::string text;
};

} // namespace haylen::debug
