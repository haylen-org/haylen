#include "debug/SelectionOverlay.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <iterator>

#include "debug/InspectorWindow.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/input/GamepadButton.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Key.hpp"
#include "haylen/input/MouseButton.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/ui/Backend.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/EventQueue.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/NodeEvent.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/input/PointerState.hpp"
#include "ui/components/buttons/Button.hpp"
#include "ui/components/choices/SegmentedControl.hpp"
#include "ui/layers/DebugLayer.hpp"

namespace haylen::debug {

// The selection lies on a plane, so the gizmo moves it along `x` and `y` and on their plane, turns it around `z` and scales it along `x` and `y`.
SelectionOverlay::SelectionOverlay() : gizmo(graphics::Gizmo::Options{.moveAxes = {.x = true, .y = true, .z = false}, .rotateAxes = {.x = false, .y = false, .z = true}, .scaleAxes = {.x = true, .y = true, .z = false}, .viewRotate = false, .size = kGizmoSize, .hitRadius = kHitRadius, .touchHitRadius = kTouchHitRadius}) {}

void SelectionOverlay::show(Picking& picking, InspectorWindow& inspector, ui::Ui& ui, const input::Input& devices, float deltaTime) {
    if (!gui) {
        create(ui);
    }

    hearBar();

    // The gizmo follows the selection while nothing drags or steers it, and the keys switch its mode and its space.
    ui::Backend& backend = ui.getBackend();
    const std::optional<Picking::Placement>& placement = picking.getPlacement();
    const std::optional<Picking::Placement3D>& placement3D = picking.getPlacement3D();
    std::optional<math::Transform3D> transform;
    std::optional<graphics::GizmoView> view;
    if (placement) {
        transform = getTransform(*placement);
        view = transform ? getView(*placement, backend) : std::nullopt;
    } else if (placement3D && placement3D->movable) {
        transform = getTransform(*placement3D);
        view = transform ? std::optional(getView(*placement3D)) : std::nullopt;
    }

    if (!view && dragging) {
        gizmo.release();
        dragging = false;
    }
    if (view && !dragging && !gizmo.isSteering()) {
        setUp(placement.has_value(), backend);
        gizmo.setTransform(*transform);
    }
    const bool typing = backend.isEditingText();
    const graphics::Gizmo::Input keys = graphics::Gizmo::readInput(devices, {});
    if (!dragging && !typing && !gizmo.isSteering()) {
        if (keys.mode) {
            gizmo.setMode(*keys.mode);
        }
        if (keys.toggleSpace) {
            gizmo.setSpace(gizmo.getSpace() == graphics::Gizmo::Space::World ? graphics::Gizmo::Space::Local : graphics::Gizmo::Space::World);
        }
    }

    bool changed = follow(picking, view ? &*view : nullptr, devices, backend);
    if (surface->hasFocus() && !typing && !dragging) {
        changed = steer(picking, view ? &*view : nullptr, keys, isAccept(devices), backend, deltaTime) || changed;
    } else {
        leaveKeys();
    }

    if (changed) {
        if (placement) {
            apply(inspector);
        } else {
            move(picking, inspector);
        }
    }

    explain(picking, inspector);
    marks.clear();
    if (view && placement) {
        markOutline(*placement, backend);
    } else if (placement3D) {
        markBox(*placement3D, backend);
    }
    if (view) {
        markGizmo(*view, backend);
    }
    if (aim && !steeringHandles) {
        markAim(backend);
    }

    surface->show(marks);
    showBar(view.has_value());
    ui.getDebugLayer().addSurface(gui);
}

// The kind of the surface belongs to the debug plugin and joins the UI of the engine with the first GUI of the pick, which lasts as long as the engine.
void SelectionOverlay::create(ui::Ui& ui) {
    ui.getComponents().add<SelectionSurface>(std::string(SelectionSurface::kKind));
    shownMode = gizmo.getMode();
    shownSpace = gizmo.getSpace();
    gui = ui.createGui(buildTree());
    surface = &dynamic_cast<SelectionSurface&>(*gui->find(kSurfaceId));
}

// The surface fills the safe area, and the bar of modes lies over it at the middle of its top.
core::Json SelectionOverlay::buildTree() const {
    core::Json items = core::Json::array();
    for (const graphics::GizmoMode mode : core::EnumNames<graphics::GizmoMode>::values()) {
        items.push_back({{"id", core::EnumNames<graphics::GizmoMode>::name(mode)}, {"text", getModeLabel(mode)}});
    }

    core::Json modes{{"kind", "haylen.segmentedControl"}, {"id", kModesId}, {"items", std::move(items)}, {"selected", core::EnumNames<graphics::GizmoMode>::name(shownMode)}};
    core::Json space{{"kind", "haylen.button"}, {"id", kSpaceId}, {"text", getSpaceLabel(shownSpace)}};
    core::Json bar{{"kind", "haylen.row"}, {"id", kBarId}, {"align", "center"}, {"margin", {{"top", kBarGap}}}, {"visible", barShown}, {"children", core::Json::array({std::move(modes), std::move(space)})}};
    core::Json top{{"kind", "haylen.column"}, {"children", core::Json::array({std::move(bar)})}};
    core::Json drawn{{"kind", core::BuiltInName::write(SelectionSurface::kKind)}, {"id", kSurfaceId}};
    return {{"kind", "haylen.stack"}, {"theme", ui::Theme::kDebugName}, {"children", core::Json::array({std::move(drawn), std::move(top)})}};
}

// A segment that a drag picks goes back to the mode that drags, since the drag keeps its mode until it ends.
void SelectionOverlay::hearBar() {
    const ui::EventQueue& events = gui->takeEvents();
    for (std::size_t index = 0; index < events.size(); ++index) {
        const ui::NodeEvent& event = events[index];
        if (const auto* changed = event.as<ui::SegmentedControl::Changed>()) {
            const std::optional<graphics::GizmoMode> mode = core::EnumNames<graphics::GizmoMode>::fromName(changed->selected);
            if (mode && !dragging) {
                gizmo.setMode(*mode);
            } else {
                gui->set(kModesId, {{"selected", core::EnumNames<graphics::GizmoMode>::name(shownMode)}});
            }
        } else if (event.is<ui::Button::Clicked>() && !dragging) {
            gizmo.setSpace(gizmo.getSpace() == graphics::Gizmo::Space::World ? graphics::Gizmo::Space::Local : graphics::Gizmo::Space::World);
        }
    }
}

std::optional<graphics::GizmoView> SelectionOverlay::getView(const Picking::Placement& placement, ui::Backend& backend) {
    if (!placement.frame.isInvertible()) {
        return std::nullopt;
    }

    const math::Rect2D safe = backend.getSafeRect();
    const math::Vec2 min = backend.toDesign(safe.getMin());
    const math::Vec2 max = backend.toDesign(safe.getMax());
    const math::Rect2D area{min.x, min.y, std::max(max.x - min.x, 1.0F), std::max(max.y - min.y, 1.0F)};
    return graphics::GizmoView::flat(placement.frame, area);
}

graphics::GizmoView SelectionOverlay::getView(const Picking::Placement3D& placement) {
    return {placement.viewProjection, placement.area};
}

std::optional<math::Transform3D> SelectionOverlay::getTransform(const Picking::Placement3D& placement) {
    const math::Mat4 world = placement.parent * placement.transform;
    if (!world.isAffine() || !world.isInvertible() || !placement.parent.isInvertible()) {
        return std::nullopt;
    }

    return math::Transform3D::fromMatrix(world);
}

// A selection of 2D lies on a plane, so the gizmo moves it along `x` and `y` and on their plane, turns it around `z` and scales it along `x` and `y`, while a selection of 3D takes every axis and the turn around the view. The size and the reach of the gizmo stay the same in points of the UI.
void SelectionOverlay::setUp(bool plane, ui::Backend& backend) {
    const float designPerPoint = getDesignPerPoint(backend);
    const float size = kGizmoSize * designPerPoint;
    if (plane == flat && size == gizmo.getOptions().size) {
        return;
    }

    flat = plane;
    graphics::Gizmo::Options options = gizmo.getOptions();
    options.moveAxes = {.x = true, .y = true, .z = !plane};
    options.rotateAxes = {.x = !plane, .y = !plane, .z = true};
    options.scaleAxes = {.x = true, .y = true, .z = !plane};
    options.viewRotate = !plane;
    options.size = size;
    options.hitRadius = kHitRadius * designPerPoint;
    options.touchHitRadius = kTouchHitRadius * designPerPoint;
    gizmo.setOptions(options);
}

std::optional<math::Transform3D> SelectionOverlay::getTransform(const Picking::Placement& placement) noexcept {
    if (placement.scale.x == 0.0F || placement.scale.y == 0.0F || !placement.position.isFinite() || !std::isfinite(placement.rotation)) {
        return std::nullopt;
    }

    return math::Transform3D{.position = {placement.position.x, placement.position.y, 0.0F}, .rotation = math::Quat::fromAxisAngle({0.0F, 0.0F, 1.0F}, placement.rotation), .scale = {placement.scale.x, placement.scale.y, 1.0F}};
}

// A finger that went down on a touch control of the app stays with the controls until it lifts.
bool SelectionOverlay::isReported(const ui::PointerState::Press& press, const input::Input& devices) noexcept {
    if (press.device == ui::PointerEvent::Device::Mouse) {
        return devices.isMouseReported();
    }

    const input::Touch* free = devices.findTouch(press.id);
    const input::Touch* finger = free != nullptr ? free : devices.findControlTouch(press.id);
    return finger == nullptr || finger->reported;
}

// A press of the main button or a finger that goes down on a handle drags it until the press ends, a press elsewhere picks what draws under it in the next frame, and the mouse or a pen that hovers the surface hovers the handles.
bool SelectionOverlay::follow(Picking& picking, const graphics::GizmoView* view, const input::Input& devices, ui::Backend& backend) {
    const ui::PointerState& state = surface->getPointerState();
    const std::optional<ui::PointerState::Press>& press = state.getPress();
    const bool main = press && press->button == input::MouseButton::Left;
    if (main && press->began) {
        const math::Vec2 start = backend.toDesign(press->start);
        dragging = view != nullptr && gizmo.press(*view, start, press->device == ui::PointerEvent::Device::Touch);
        if (!dragging) {
            picking.request(start);
        }
    }

    if (dragging && main && press->isHeld()) {
        return gizmo.drag(*view, backend.toDesign(press->position), isReported(*press, devices));
    }
    if (dragging) {
        gizmo.release();
        dragging = false;
    }
    if (view != nullptr) {
        const std::optional<math::Vec2> pointer = state.isHovered() ? backend.getPointer().getPosition() : std::nullopt;
        gizmo.hover(*view, pointer ? std::optional(view->getRay(backend.toDesign(*pointer))) : std::nullopt, backend.getPointer().isFingerLike());
    }

    return false;
}

// The aim starts at the middle of the safe area and stays inside it. A handle that the keys pick takes the directions until accept goes back to the aim, and a selection that goes away gives them back to the aim too.
bool SelectionOverlay::steer(Picking& picking, const graphics::GizmoView* view, const graphics::Gizmo::Input& keys, bool accept, ui::Backend& backend, float deltaTime) {
    const math::Rect2D safe = backend.getSafeRect();
    const math::Vec2 safeMin = backend.toDesign(safe.getMin());
    const math::Vec2 safeMax = backend.toDesign(safe.getMax());
    if (!aim) {
        aim = backend.toDesign(safe.getCenter());
    }

    if (view == nullptr) {
        if (gizmo.isSteering()) {
            gizmo.release();
        }
        steeringHandles = false;
    } else if (keys.nextHandle) {
        steeringHandles = true;
        gizmo.focusNext(*view, 1);
    }

    if (steeringHandles) {
        if (accept) {
            leaveKeys();
            aim = backend.toDesign(safe.getCenter());
            return false;
        }

        const math::Vec2 travel = keys.steer * (gizmo.getOptions().steerSpeed * deltaTime);
        if (!travel.isZero()) {
            return gizmo.steer(*view, travel);
        }
        if (gizmo.isSteering()) {
            gizmo.release();
        }

        return false;
    }

    const math::Vec2 moved = *aim + keys.steer * (kAimSpeed * getDesignPerPoint(backend) * deltaTime);
    aim = math::Vec2{std::clamp(moved.x, safeMin.x, safeMax.x), std::clamp(moved.y, safeMin.y, safeMax.y)};
    if (accept) {
        picking.request(*aim);
    }

    return false;
}

void SelectionOverlay::leaveKeys() {
    if (gizmo.isSteering()) {
        gizmo.release();
    }

    steeringHandles = false;
    aim.reset();
}

// Accept takes the keys and the button of the built-in binding of the action that presses a control, which the play area keeps from the UI while it holds the focus.
bool SelectionOverlay::isAccept(const input::Input& devices) noexcept {
    return devices.isKeyPressed(input::Key::Enter) || devices.isKeyPressed(input::Key::KeypadEnter) || devices.isKeyPressed(input::Key::Space) || devices.isGamepadPressed(0, input::GamepadButton::South);
}

float SelectionOverlay::getDesignPerPoint(ui::Backend& backend) {
    const math::Vec2 middle = backend.getSafeRect().getCenter();
    return (backend.toDesign(middle + math::Vec2{1.0F, 0.0F}) - backend.toDesign(middle)).getLength();
}

// A move sets the position, a turn the rotation and a scale the scale on both axes, so a drag never rewrites what it does not change.
void SelectionOverlay::apply(InspectorWindow& inspector) {
    const math::Transform3D& transform = gizmo.getTransform();
    switch (gizmo.getMode()) {
    case graphics::GizmoMode::Move:
        set(inspector, "x", transform.position.x);
        set(inspector, "y", transform.position.y);
        return;
    case graphics::GizmoMode::Rotate:
        set(inspector, "rotation", 2.0F * std::atan2(transform.rotation.z, transform.rotation.w));
        return;
    case graphics::GizmoMode::Scale:
        break;
    }

    set(inspector, "scaleX", transform.scale.x);
    set(inspector, "scaleY", transform.scale.y);
}

// The transform takes the space of the parent of the selection back out of the place of the gizmo in the world.
void SelectionOverlay::move(Picking& picking, InspectorWindow& inspector) const {
    const math::Mat4 local = picking.getPlacement3D()->parent.getAffineInverse() * gizmo.getTransform().toMatrix();
    if (local.isInvertible()) {
        inspector.move(picking, local);
    }
}

void SelectionOverlay::explain(const Picking& picking, InspectorWindow& inspector) {
    const std::optional<Picking::Tag>& selected = picking.getSelected();
    if (explained && explained != selected) {
        explained.reset();
        inspector.tell({});
    }

    const std::optional<Picking::Placement3D>& placement = picking.getPlacement3D();
    if (placement && !placement->movable && !explained) {
        explained = selected;
        inspector.tell(kFixedText);
    }
}

void SelectionOverlay::set(InspectorWindow& inspector, std::string_view key, float value) {
    path[1] = key;
    text.clear();
    std::format_to(std::back_inserter(text), "{}", value);
    inspector.apply(path, text);
}

void SelectionOverlay::markOutline(const Picking::Placement& placement, ui::Backend& backend) {
    std::array<math::Vec2, 4> outline{};
    for (std::size_t corner = 0; corner < outline.size(); ++corner) {
        outline[corner] = backend.toUi(placement.outline[corner]);
    }

    marks.addLine(outline, kLineWidth, kAccentColor, true);
}

// The outline of a selection of 3D is the box that bounds what it draws, whose twelve edges join the corners that differ along one axis, and an edge with a corner behind the eye leaves no line.
void SelectionOverlay::markBox(const Picking::Placement3D& placement, ui::Backend& backend) {
    const graphics::GizmoView view = getView(placement);
    const math::Mat4 world = placement.parent * placement.transform;
    const math::Box3D& box = placement.bounds;
    std::array<std::optional<math::Vec2>, 8> corners{};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        const math::Vec3 point{(corner & 1U) != 0 ? box.max.x : box.min.x, (corner & 2U) != 0 ? box.max.y : box.min.y, (corner & 4U) != 0 ? box.max.z : box.min.z};
        corners[corner] = toScreen(view, backend, world, point);
    }

    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        for (const std::size_t axis : {1U, 2U, 4U}) {
            const std::size_t other = corner | axis;
            if (other == corner || !corners[corner] || !corners[other]) {
                continue;
            }

            const std::array<math::Vec2, 2> edge{*corners[corner], *corners[other]};
            marks.addLine(edge, kLineWidth, kAccentColor, false);
        }
    }
}

// The aim shows as a ring with a dot in its middle.
void SelectionOverlay::markAim(ui::Backend& backend) {
    const math::Vec2 center = backend.toUi(*aim);
    std::array<math::Vec2, kRingSegments> ring{};
    for (int segment = 0; segment < kRingSegments; ++segment) {
        const float turn = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(kRingSegments);
        ring[static_cast<std::size_t>(segment)] = center + math::Vec2{std::cos(turn), std::sin(turn)} * kAimRadius;
    }

    marks.addLine(ring, kLineWidth, kAccentColor, true);
    marks.addDisc(center, kLineWidth, kAccentColor);
}

void SelectionOverlay::markGizmo(const graphics::GizmoView& view, ui::Backend& backend) {
    gizmo.layout(view);
    for (const graphics::GizmoPiece& piece : gizmo.getPieces()) {
        markPiece(view, piece, backend);
    }
}

// The pieces show as their outlines on the plane of the selection: a line as a thick segment, a cone as a triangle, a cube and a square as quads, a sphere as a disc and a ring as a thick closed line.
void SelectionOverlay::markPiece(const graphics::GizmoView& view, const graphics::GizmoPiece& piece, ui::Backend& backend) {
    const std::optional<math::Vec2> center = toScreen(view, backend, piece.transform, {});
    const std::optional<math::Vec2> side = toScreen(view, backend, piece.transform, {1.0F, 0.0F, 0.0F});
    const std::optional<math::Vec2> across = toScreen(view, backend, piece.transform, {0.0F, 1.0F, 0.0F});
    if (!center || !side || !across) {
        return;
    }

    const float radius = std::max((*side - *center).getLength(), (*across - *center).getLength());
    switch (piece.shape) {
    case graphics::GizmoPiece::Shape::Line: {
        const std::optional<math::Vec2> end = toScreen(view, backend, piece.transform, {0.0F, 0.0F, 1.0F});
        if (end) {
            const std::array<math::Vec2, 2> segment{*center, *end};
            marks.addLine(segment, std::max(radius * 2.0F, 1.0F), piece.color, false);
        }
        return;
    }
    case graphics::GizmoPiece::Shape::Cone: {
        const std::optional<math::Vec2> tip = toScreen(view, backend, piece.transform, {0.0F, 0.0F, 1.0F});
        if (!tip) {
            return;
        }

        const math::Vec2 along = *tip - *center;
        const float length = std::max(along.getLength(), 1.0e-3F);
        const math::Vec2 normal{-along.y / length * radius, along.x / length * radius};
        const std::array<math::Vec2, 3> triangle{*tip, *center + normal, *center - normal};
        marks.addPolygon(triangle, piece.color);
        return;
    }
    case graphics::GizmoPiece::Shape::Cube:
    case graphics::GizmoPiece::Shape::Quad: {
        constexpr std::array<math::Vec3, 4> kCorners{math::Vec3{-1.0F, -1.0F, 0.0F}, math::Vec3{1.0F, -1.0F, 0.0F}, math::Vec3{1.0F, 1.0F, 0.0F}, math::Vec3{-1.0F, 1.0F, 0.0F}};
        std::array<math::Vec2, 4> quad{};
        for (std::size_t corner = 0; corner < kCorners.size(); ++corner) {
            const std::optional<math::Vec2> point = toScreen(view, backend, piece.transform, kCorners[corner]);
            if (!point) {
                return;
            }
            quad[corner] = *point;
        }

        marks.addPolygon(quad, piece.color);
        return;
    }
    case graphics::GizmoPiece::Shape::Sphere:
        marks.addDisc(*center, radius, piece.color);
        return;
    case graphics::GizmoPiece::Shape::Ring:
        break;
    }

    std::array<math::Vec2, kRingSegments> ring{};
    for (int segment = 0; segment < kRingSegments; ++segment) {
        const float turn = math::Math::kTau * static_cast<float>(segment) / static_cast<float>(kRingSegments);
        const std::optional<math::Vec2> point = toScreen(view, backend, piece.transform, {std::cos(turn), std::sin(turn), 0.0F});
        if (!point) {
            return;
        }
        ring[static_cast<std::size_t>(segment)] = *point;
    }

    marks.addLine(ring, std::max(piece.tube * radius * 2.0F, 1.0F), piece.color, true);
}

// The bar shows while a selection does, with the mode and the space of the gizmo, and changes its nodes only when they change.
void SelectionOverlay::showBar(bool visible) {
    if (visible != barShown) {
        barShown = visible;
        gui->set(kBarId, {{"visible", visible}});
    }

    if (gizmo.getMode() != shownMode) {
        shownMode = gizmo.getMode();
        gui->set(kModesId, {{"selected", core::EnumNames<graphics::GizmoMode>::name(shownMode)}});
    }

    if (gizmo.getSpace() != shownSpace) {
        shownSpace = gizmo.getSpace();
        gui->set(kSpaceId, {{"text", getSpaceLabel(shownSpace)}});
    }
}

std::optional<math::Vec2> SelectionOverlay::toScreen(const graphics::GizmoView& view, ui::Backend& backend, const math::Mat4& transform, math::Vec3 point) {
    const math::Vec4 placed = transform * math::Vec4::fromVec3(point, 1.0F);
    const std::optional<math::Vec2> design = view.project(placed.getXyz());
    if (!design) {
        return std::nullopt;
    }

    return backend.toUi(*design);
}

std::string_view SelectionOverlay::getModeLabel(graphics::GizmoMode mode) noexcept {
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

std::string_view SelectionOverlay::getSpaceLabel(graphics::Gizmo::Space space) noexcept {
    return space == graphics::Gizmo::Space::World ? "World" : "Local";
}

} // namespace haylen::debug
