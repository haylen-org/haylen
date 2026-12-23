#include "3d/graphics/GuiPanels3D.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "3d/graphics/BillboardKit3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::graphics3d {

GuiPanels3D::GuiPanels3D(core::Engine& owner, ui::Ui& interface, std::shared_ptr<BillboardKit3D> sharedKit, core::Lifetime lifetime) : engine(&owner), ui(&interface), kit(std::move(sharedKit)), pointers(std::make_shared<Pointers>(*this)), watcher(std::make_shared<Presses>(*this)) {
    ui->addLayer(pointers, lifetime);
    ui->addLayer(watcher, std::move(lifetime));
}

void GuiPanels3D::stop() noexcept {
    ui->removeLayer(*pointers);
    ui->removeLayer(*watcher);
    engine = nullptr;
    ui = nullptr;
    focused = nullptr;
    drawing = {};
    shown = {};
    presses.clear();
}

void GuiPanels3D::add(GuiPanel3D& panel) {
    panels.push_back(&panel);
}

void GuiPanels3D::remove(const GuiPanel3D& panel) noexcept {
    std::erase(panels, &panel);
    if (focused == panel.getSurface().get()) {
        focused = nullptr;
    }
}

// The panels of a world hear of a view one after the other, so only the last view kept can be the same one.
void GuiPanels3D::noticeView(const RenderWorld3D::View& view) {
    if (drawing.count > 0) {
        const ScreenView& last = drawing.slots[drawing.count - 1];
        if (last.order == *view.screenOrder && last.world.lock() == view.world && last.camera == view.camera) {
            return;
        }
    }

    if (drawing.count == drawing.slots.size()) {
        drawing.slots.emplace_back();
    }

    ScreenView& kept = drawing.slots[drawing.count++];
    kept.world = view.world;
    kept.camera = view.camera;
    kept.destination = view.destination;
    kept.order = *view.screenOrder;
}

void GuiPanels3D::focus(const ui::Surface& surface) {
    ui->setFocusedSurface(&surface);
    focused = &surface;
}

// The views lie from the bottom to the top, in their order and then in the order that they drew in, so the first one from the end that a point lies in is the one that the person sees there.
bool GuiPanels3D::settle() {
    const bool wasMoving = std::exchange(moving, false);
    if (!std::exchange(drew, false)) {
        return wasMoving;
    }

    std::swap(drawing, shown);
    drawing.count = 0;
    std::stable_sort(shown.slots.begin(), shown.slots.begin() + static_cast<std::ptrdiff_t>(shown.count), [](const ScreenView& first, const ScreenView& second) { return first.order < second.order; });
    ++frame;

    bool changed = false;
    for (GuiPanel3D* panel : panels) {
        changed = panel->settle() || changed;
    }

    return changed || wasMoving;
}

bool GuiPanels3D::covers(const ScreenView& view, math::Vec2 point) {
    const math::Rect2D& whole = view.destination;
    const math::Rect2D part = view.camera.scissor.value_or(view.camera.viewport);
    const math::Rect2D drawn{whole.x + part.x * whole.width, whole.y + part.y * whole.height, part.width * whole.width, part.height * whole.height};
    return drawn.contains(point) && view.camera.getViewArea(whole).contains(point);
}

bool GuiPanels3D::castInto(const ScreenView& view, const ui::PointerEvent& event, math::Vec2 point) {
    const std::shared_ptr<RenderWorld3D> world = view.world.lock();
    if (!world) {
        return false;
    }

    const math::Vec2 size = Graphics3DPlugin::getViewSize(*engine, view.camera, view.destination);
    return world->point(event, view.camera.getRay(point, view.destination), {.layers = view.camera.layers, .camera = &view.camera, .viewSize = size});
}

// A pointer leaves the panels of the worlds that no view shows under it, or of every world but the one that took it, such as those of a view that another one covers.
void GuiPanels3D::leaveOthers(const RenderWorld3D* taker, std::optional<math::Vec2> point, const ui::PointerEvent& event) {
    ui::PointerEvent leave = event;
    leave.kind = ui::PointerEvent::Kind::Leave;
    for (std::size_t index = 0; index < shown.count; ++index) {
        const std::shared_ptr<RenderWorld3D> world = shown.slots[index].world.lock();
        if (!world || world.get() == taker || !world->hasPointers()) {
            continue;
        }

        const auto last = shown.slots.begin() + static_cast<std::ptrdiff_t>(shown.count);
        const bool under = point && std::any_of(shown.slots.begin(), last, [&world, &point](const ScreenView& view) { return view.world.lock() == world && covers(view, *point); });
        if (!under) {
            static_cast<void>(world->point(leave, {}, {}));
        }
    }
}

// The press goes on through the view that showed what it pressed, also outside its area, and ends without pressing anything once no view shows that world there.
bool GuiPanels3D::continuePress(std::size_t index, const ui::PointerEvent& event, math::Vec2 point) {
    const Press press = presses[index];
    const std::shared_ptr<RenderWorld3D> world = press.world.lock();
    const auto last = shown.slots.begin() + static_cast<std::ptrdiff_t>(shown.count);
    const auto view = std::find_if(shown.slots.begin(), last, [&press, &world](const ScreenView& entry) { return entry.order == press.order && entry.world.lock() == world; });
    const bool lost = !world || view == last;
    if (lost || event.kind == ui::PointerEvent::Kind::Up || event.kind == ui::PointerEvent::Kind::Cancel) {
        presses.erase(presses.begin() + static_cast<std::ptrdiff_t>(index));
    }

    if (!lost) {
        static_cast<void>(castInto(*view, event, point));
        return true;
    }

    if (world) {
        ui::PointerEvent cancel = event;
        cancel.kind = ui::PointerEvent::Kind::Cancel;
        static_cast<void>(world->point(cancel, {}, {}));
    }

    return true;
}

bool GuiPanels3D::cast(const ui::PointerEvent& event) {
    using Kind = ui::PointerEvent::Kind;
    const math::Vec2 point = engine->getService<graphics::Viewport>().toDesign(event.framebufferPosition);
    const auto press = std::ranges::find_if(presses, [&event](const Press& entry) { return entry.device == event.device && entry.id == event.id; });
    if (press != presses.end()) {
        return continuePress(static_cast<std::size_t>(press - presses.begin()), event, point);
    }

    if (event.kind == Kind::Leave) {
        leaveOthers(nullptr, std::nullopt, event);
        return false;
    }

    // A locked mouse has no place on the screen, and the app aims with it through `RenderWorld3D::point`.
    if (event.device == ui::PointerEvent::Device::Mouse && engine->getWindow().getMouseMode() == platform::Window::MouseMode::Locked) {
        leaveOthers(nullptr, std::nullopt, event);
        return false;
    }

    for (std::size_t index = shown.count; index > 0; --index) {
        const ScreenView& view = shown.slots[index - 1];
        if (!covers(view, point) || !castInto(view, event, point)) {
            continue;
        }

        const std::shared_ptr<RenderWorld3D> world = view.world.lock();
        if (event.kind == Kind::Down) {
            presses.push_back({.device = event.device, .id = event.id, .world = world, .order = view.order});
        }

        leaveOthers(world.get(), std::nullopt, event);
        return true;
    }

    leaveOthers(nullptr, point, event);
    return false;
}

bool GuiPanels3D::Pointers::hitTest(math::Vec2) const {
    return false;
}

bool GuiPanels3D::Pointers::handlePointer(const ui::PointerEvent& event) {
    const bool taken = panels.cast(event);
    if (event.device == ui::PointerEvent::Device::Mouse) {
        panels.hovering = taken;
    }

    return taken;
}

bool GuiPanels3D::Pointers::isUsingPointer(bool held) const {
    return held || panels.hovering;
}

bool GuiPanels3D::Presses::hitTest(math::Vec2) const {
    return false;
}

bool GuiPanels3D::Presses::handlePointer(const ui::PointerEvent& event) {
    if (event.kind == ui::PointerEvent::Kind::Down && panels.focused != nullptr) {
        const ui::Surface* held = std::exchange(panels.focused, nullptr);
        if (panels.ui->getFocusedSurface() == held) {
            panels.ui->setFocusedSurface(nullptr);
        }
    }

    return false;
}

} // namespace haylen::graphics3d
