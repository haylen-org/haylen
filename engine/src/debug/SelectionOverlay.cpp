#include "debug/SelectionOverlay.hpp"

#include <imgui_internal.h>

#include <algorithm>
#include <cmath>
#include <format>
#include <iterator>

#include "debug/DebugWindow.hpp"
#include "debug/InspectorWindow.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Transform2D.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/ui/Backend.hpp"

namespace haylen::debug {

// The selection lies on a plane, so the gizmo moves it along `x` and `y` and on their plane, turns it around `z` and scales it along `x` and `y`.
SelectionOverlay::SelectionOverlay() : gizmo(graphics::Gizmo::Options{.moveAxes = {.x = true, .y = true, .z = false}, .rotateAxes = {.x = false, .y = false, .z = true}, .scaleAxes = {.x = true, .y = true, .z = false}, .viewRotate = false, .size = kGizmoSize, .hitRadius = kHitRadius, .touchHitRadius = kTouchHitRadius}) {}

void SelectionOverlay::draw(Picking& picking, InspectorWindow& inspector, Inspector::Provider& provider, ui::Backend& backend, const input::Input& devices) {
    const math::Rect safe = backend.getSafeRect();
    constexpr ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::SetNextWindowPos({safe.x, safe.y});
    ImGui::SetNextWindowSize({safe.width, safe.height});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.0F, 0.0F});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::Begin(kWindowName.data(), nullptr, flags);
    ImGui::PopStyleVar(2);
    ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());

    // The gizmo follows the selection while nothing drags it, and the keys switch its mode and its space.
    const std::optional<Picking::Placement>& placement = picking.getPlacement();
    const std::optional<math::Transform3D> transform = placement ? getTransform(*placement) : std::nullopt;
    const std::optional<graphics::GizmoView> view = transform ? getView(*placement, backend) : std::nullopt;
    if (!view && dragging) {
        gizmo.release();
        dragging = false;
    }
    if (view && !dragging) {
        gizmo.setTransform(*transform);
        const math::Vec2 middle = safe.getCenter();
        const float designPerPoint = (backend.toDesign(middle + math::Vec2{1.0F, 0.0F}) - backend.toDesign(middle)).getLength();
        graphics::Gizmo::Options options = gizmo.getOptions();
        options.size = kGizmoSize * designPerPoint;
        options.hitRadius = kHitRadius * designPerPoint;
        options.touchHitRadius = kTouchHitRadius * designPerPoint;
        if (options.size != gizmo.getOptions().size) {
            gizmo.setOptions(options);
        }
    }
    if (!dragging && !ImGui::GetIO().WantTextInput) {
        const graphics::Gizmo::Input keys = graphics::Gizmo::readInput(devices, {});
        if (keys.mode) {
            gizmo.setMode(*keys.mode);
        }
        if (keys.toggleSpace) {
            gizmo.setSpace(gizmo.getSpace() == graphics::Gizmo::Space::World ? graphics::Gizmo::Space::Local : graphics::Gizmo::Space::World);
        }
    }

    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##surface", {safe.width, safe.height});
    if (follow(picking, view ? &*view : nullptr, backend)) {
        apply(inspector, provider);
    }

    if (view) {
        ImDrawList& list = *ImGui::GetWindowDrawList();
        std::array<ImVec2, 4> outline{};
        for (std::size_t corner = 0; corner < outline.size(); ++corner) {
            const math::Vec2 point = backend.toUi(placement->outline[corner]);
            outline[corner] = {point.x, point.y};
        }

        list.AddPolyline(outline.data(), static_cast<int>(outline.size()), ImGui::GetColorU32(DebugWindow::kAccentColor), kLineWidth, ImDrawFlags_Closed);
        gizmo.layout(*view);
        for (const graphics::GizmoPiece& piece : gizmo.getPieces()) {
            drawPiece(list, *view, piece, backend);
        }

        drawModes(safe);
    }

    ImGui::End();
}

std::optional<graphics::GizmoView> SelectionOverlay::getView(const Picking::Placement& placement, ui::Backend& backend) {
    if (!placement.frame.isInvertible()) {
        return std::nullopt;
    }

    const math::Rect safe = backend.getSafeRect();
    const math::Vec2 min = backend.toDesign(safe.getMin());
    const math::Vec2 max = backend.toDesign(safe.getMax());
    const math::Rect area{min.x, min.y, std::max(max.x - min.x, 1.0F), std::max(max.y - min.y, 1.0F)};
    return graphics::GizmoView::flat(placement.frame, area);
}

std::optional<math::Transform3D> SelectionOverlay::getTransform(const Picking::Placement& placement) noexcept {
    if (placement.scale.x == 0.0F || placement.scale.y == 0.0F || !placement.position.isFinite() || !std::isfinite(placement.rotation)) {
        return std::nullopt;
    }

    return math::Transform3D{.position = {placement.position.x, placement.position.y, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, placement.rotation), .scale = {placement.scale.x, placement.scale.y, 1.0F}};
}

// A press on a handle drags it until the press ends, a press elsewhere picks what draws under it in the next frame, and a pointer that is up hovers the handles.
bool SelectionOverlay::follow(Picking& picking, const graphics::GizmoView* view, ui::Backend& backend) {
    const ImGuiIO& io = ImGui::GetIO();
    const bool touch = io.MouseSource == ImGuiMouseSource_TouchScreen;
    if (ImGui::IsItemActivated()) {
        const math::Vec2 pressed = backend.toDesign({io.MouseClickedPos[0].x, io.MouseClickedPos[0].y});
        dragging = view != nullptr && gizmo.press(*view, pressed, touch);
        if (!dragging) {
            picking.request(pressed);
        }
    }

    const math::Vec2 pointer = backend.toDesign({io.MousePos.x, io.MousePos.y});
    if (dragging && ImGui::IsItemActive()) {
        backend.keepDrag(ImGui::GetItemID());
        return gizmo.drag(*view, pointer);
    }
    if (dragging) {
        gizmo.release();
        dragging = false;
    }
    if (view != nullptr) {
        gizmo.hover(*view, ImGui::IsItemHovered() ? std::optional(view->getRay(pointer)) : std::nullopt, touch);
    }

    return false;
}

// A move sets the position, a turn the rotation and a scale the scale on both axes, so a drag never rewrites what it does not change.
void SelectionOverlay::apply(InspectorWindow& inspector, Inspector::Provider& provider) {
    const math::Transform3D& transform = gizmo.getTransform();
    switch (gizmo.getMode()) {
    case graphics::GizmoMode::Move:
        set(inspector, provider, "x", transform.position.x);
        set(inspector, provider, "y", transform.position.y);
        return;
    case graphics::GizmoMode::Rotate:
        set(inspector, provider, "rotation", 2.0F * std::atan2(transform.rotation.z, transform.rotation.w));
        return;
    case graphics::GizmoMode::Scale:
        break;
    }

    set(inspector, provider, "scaleX", transform.scale.x);
    set(inspector, provider, "scaleY", transform.scale.y);
}

void SelectionOverlay::set(InspectorWindow& inspector, Inspector::Provider& provider, std::string_view key, float value) {
    path[1] = key;
    text.clear();
    std::format_to(std::back_inserter(text), "{}", value);
    inspector.apply(provider, path, text);
}

// The bar shows the three modes and the space of the axes at the top of the safe area, with the mode that shows in the color of the accent.
void SelectionOverlay::drawModes(const math::Rect& safe) {
    constexpr auto kModes = core::EnumNames<graphics::GizmoMode>::values();
    const char* space = gizmo.getSpace() == graphics::Gizmo::Space::World ? "World" : "Local";
    const ImGuiStyle& style = ImGui::GetStyle();
    float width = ImGui::CalcTextSize(space).x + style.FramePadding.x * 2.0F;
    for (const graphics::GizmoMode mode : kModes) {
        width += ImGui::CalcTextSize(getModeLabel(mode)).x + style.FramePadding.x * 2.0F + style.ItemSpacing.x;
    }

    ImGui::SetCursorScreenPos({safe.x + (safe.width - width) * 0.5F, safe.y + kBarGap});
    for (const graphics::GizmoMode mode : kModes) {
        const bool current = gizmo.getMode() == mode;
        ImGui::PushStyleColor(ImGuiCol_Text, current ? DebugWindow::kAccentColor : DebugWindow::kTextColor);
        ImGui::PushStyleColor(ImGuiCol_Button, DebugWindow::kBackgroundColor);
        if (ImGui::Button(getModeLabel(mode), {0.0F, kBarHeight}) && !dragging) {
            gizmo.setMode(mode);
        }
        ImGui::PopStyleColor(2);
        ImGui::SameLine();
    }

    ImGui::PushStyleColor(ImGuiCol_Button, DebugWindow::kBackgroundColor);
    if (ImGui::Button(space, {0.0F, kBarHeight}) && !dragging) {
        gizmo.setSpace(gizmo.getSpace() == graphics::Gizmo::Space::World ? graphics::Gizmo::Space::Local : graphics::Gizmo::Space::World);
    }
    ImGui::PopStyleColor();
}

const char* SelectionOverlay::getModeLabel(graphics::GizmoMode mode) noexcept {
    switch (mode) {
    case graphics::GizmoMode::Move:
        return "Move";
    case graphics::GizmoMode::Rotate:
        return "Rotate";
    case graphics::GizmoMode::Scale:
        return "Scale";
    }

    return "Move";
}

// The pieces draw as their outlines on the plane of the selection: a line as a thick segment, a cone as a triangle, a cube and a square as quads, a sphere as a disc and a ring as a thick closed line.
void SelectionOverlay::drawPiece(ImDrawList& list, const graphics::GizmoView& view, const graphics::GizmoPiece& piece, ui::Backend& backend) {
    const ImU32 color = ImGui::GetColorU32(ImVec4{piece.color.r, piece.color.g, piece.color.b, piece.color.a});
    const std::optional<ImVec2> center = toScreen(view, backend, piece.transform, {});
    const std::optional<ImVec2> side = toScreen(view, backend, piece.transform, {1.0F, 0.0F, 0.0F});
    const std::optional<ImVec2> across = toScreen(view, backend, piece.transform, {0.0F, 1.0F, 0.0F});
    if (!center || !side || !across) {
        return;
    }

    const float radius = std::max(std::hypot(side->x - center->x, side->y - center->y), std::hypot(across->x - center->x, across->y - center->y));
    switch (piece.shape) {
    case graphics::GizmoPiece::Shape::Line: {
        const std::optional<ImVec2> end = toScreen(view, backend, piece.transform, {0.0F, 0.0F, 1.0F});
        if (end) {
            list.AddLine(*center, *end, color, std::max(radius * 2.0F, 1.0F));
        }
        return;
    }
    case graphics::GizmoPiece::Shape::Cone: {
        const std::optional<ImVec2> tip = toScreen(view, backend, piece.transform, {0.0F, 0.0F, 1.0F});
        if (!tip) {
            return;
        }

        const ImVec2 along{tip->x - center->x, tip->y - center->y};
        const float length = std::max(std::hypot(along.x, along.y), 1.0e-3F);
        const ImVec2 normal{-along.y / length * radius, along.x / length * radius};
        list.AddTriangleFilled(*tip, {center->x + normal.x, center->y + normal.y}, {center->x - normal.x, center->y - normal.y}, color);
        return;
    }
    case graphics::GizmoPiece::Shape::Cube:
    case graphics::GizmoPiece::Shape::Quad: {
        const std::array<math::Vec3, 4> corners{math::Vec3{-1.0F, -1.0F, 0.0F}, math::Vec3{1.0F, -1.0F, 0.0F}, math::Vec3{1.0F, 1.0F, 0.0F}, math::Vec3{-1.0F, 1.0F, 0.0F}};
        std::array<ImVec2, 4> points{};
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            const std::optional<ImVec2> point = toScreen(view, backend, piece.transform, corners[corner]);
            if (!point) {
                return;
            }
            points[corner] = *point;
        }

        list.AddQuadFilled(points[0], points[1], points[2], points[3], color);
        return;
    }
    case graphics::GizmoPiece::Shape::Sphere:
        list.AddCircleFilled(*center, radius, color);
        return;
    case graphics::GizmoPiece::Shape::Ring:
        break;
    }

    std::array<ImVec2, kRingSegments> points{};
    for (int segment = 0; segment < kRingSegments; ++segment) {
        const float turn = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(kRingSegments);
        const std::optional<ImVec2> point = toScreen(view, backend, piece.transform, {std::cos(turn), std::sin(turn), 0.0F});
        if (!point) {
            return;
        }
        points[static_cast<std::size_t>(segment)] = *point;
    }

    list.AddPolyline(points.data(), kRingSegments, color, std::max(piece.tube * radius * 2.0F, 1.0F), ImDrawFlags_Closed);
}

std::optional<ImVec2> SelectionOverlay::toScreen(const graphics::GizmoView& view, ui::Backend& backend, const math::Mat4& transform, math::Vec3 point) {
    const math::Vec4 placed = transform * math::Vec4::fromVec3(point, 1.0F);
    const std::optional<math::Vec2> design = view.project(placed.getXyz());
    if (!design) {
        return std::nullopt;
    }

    const math::Vec2 ui = backend.toUi(*design);
    return ImVec2{ui.x, ui.y};
}

void SelectionOverlay::raise(std::span<const char* const> titles) {
    std::array<ImGuiWindow*, 4> windows{};
    std::size_t count = 0;
    for (const char* title : titles) {
        if (ImGuiWindow* window = ImGui::FindWindowByName(title); window != nullptr && count < windows.size()) {
            windows[count++] = window;
        }
    }

    const auto found = std::span(windows.data(), count);
    std::ranges::sort(found, {}, [](ImGuiWindow* window) { return ImGui::FindWindowDisplayIndex(window); });
    for (ImGuiWindow* window : found) {
        ImGui::BringWindowToDisplayFront(window);
    }
}

} // namespace haylen::debug
