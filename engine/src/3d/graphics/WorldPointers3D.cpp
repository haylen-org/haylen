#include "3d/graphics/WorldPointers3D.hpp"

#include <algorithm>
#include <memory>
#include <span>
#include <tuple>
#include <utility>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::graphics3d {

WorldPointers3D::WorldPointers3D(core::Engine& owner, ui::Ui& interface, core::Lifetime lifetime) : engine(&owner), ui(&interface), pointers(std::make_shared<Pointers>(*this)) {
    ui->addLayer(pointers, std::move(lifetime));
}

void WorldPointers3D::stop() noexcept {
    ui->removeLayer(*pointers);
    engine = nullptr;
    ui = nullptr;
    drawing = {};
    shown = {};
    presses.clear();
    hover.reset();
    holder.reset();
}

// The parts of a world hear of a view one after the other, so only the last view kept can be the same one.
void WorldPointers3D::noticeView(const RenderWorld3D::View& view) {
    if (!view.screenOrder) {
        return;
    }

    if (drawing.count > 0) {
        const ScreenView& last = drawing.slots[drawing.count - 1];
        if (last.order == *view.screenOrder && last.world.lock() == view.world && last.camera == view.camera) {
            return;
        }
    }

    if (drawing.count == drawing.slots.size()) {
        drawing.slots.emplace_back();
    }

    ScreenView& kept = drawing.slots[drawing.count];
    kept.place = drawing.count++;
    kept.world = view.world;
    kept.camera = view.camera;
    kept.destination = view.destination;
    kept.order = *view.screenOrder;
    kept.origin = view.world->getOrigin();
}

// The views lie from the bottom to the top, in their order and then in the order that they drew in, so the first one from the end that a point lies in is the one that the person sees there.
void WorldPointers3D::settle() {
    if (!std::exchange(drew, false)) {
        return;
    }

    std::swap(drawing, shown);
    drawing.count = 0;
    const std::span<ScreenView> views(shown.slots.data(), shown.count);
    std::ranges::sort(views, [](const ScreenView& first, const ScreenView& second) { return std::tie(first.order, first.place) < std::tie(second.order, second.place); });
    followPresses();
    followHover();
}

void WorldPointers3D::followOrigins() {
    for (std::size_t index = 0; index < shown.count; ++index) {
        ScreenView& view = shown.slots[index];
        const std::shared_ptr<RenderWorld3D> world = view.world.lock();
        if (world && world->getOrigin() != view.origin) {
            view.camera.shiftOrigin(world->getOrigin() - view.origin);
            view.origin = world->getOrigin();
        }
    }
}

// A press whose ray stayed the same met nothing new, since what a press does follows its ray alone.
void WorldPointers3D::followPresses() {
    for (std::size_t index = 0; index < presses.size(); ++index) {
        ui::PointerEvent move = presses[index].event;
        move.kind = ui::PointerEvent::Kind::Move;
        const math::Vec2 point = engine->getService<graphics::Viewport>().toDesign(move.framebufferPosition);
        const ScreenView* view = findView(presses[index]);
        if (view == nullptr || view->camera.getRay(point, view->destination) != presses[index].ray) {
            static_cast<void>(continuePress(index, move, point));
        }
    }
}

// The mouse that a finger drives for the app and a mouse that moved on over a GUI are elsewhere than the last event told, and a GUI that came up under the pointer takes it from the world.
void WorldPointers3D::followHover() {
    if (!hover || std::ranges::any_of(presses, [this](const Press& press) { return press.event.device == hover->device; })) {
        return;
    }

    const input::Input& devices = engine->getService<input::Input>();
    const math::Vec2 point = engine->getService<graphics::Viewport>().toDesign(hover->framebufferPosition);
    if (!devices.isMouseInside() || devices.getMousePosition() != point) {
        return;
    }

    ui::PointerEvent event = *hover;
    if (ui->isCovering(point)) {
        event.kind = ui::PointerEvent::Kind::Leave;
        static_cast<void>(hear(event));
        return;
    }

    lookUnder(point);
    if (seen != sights) {
        std::swap(seen, sights);
        event.kind = ui::PointerEvent::Kind::Move;
        static_cast<void>(hear(event));
    }
}

void WorldPointers3D::lookUnder(math::Vec2 point) {
    seen.clear();
    for (std::size_t index = 0; index < shown.count; ++index) {
        const ScreenView& view = shown.slots[index];
        const std::shared_ptr<RenderWorld3D> world = view.world.lock();
        if (!world || !covers(view, point)) {
            continue;
        }

        const std::optional<RenderWorld3D::Hit> hit = world->castPointer(view.camera.getRay(point, view.destination), false, getReach(view));
        seen.push_back(hit ? Sight{.world = world.get(), .instance = hit->instance, .copy = hit->copy, .point = hit->point} : Sight{.world = world.get()});
    }
}

bool WorldPointers3D::covers(const ScreenView& view, math::Vec2 point) {
    const math::Rect2D& whole = view.destination;
    const math::Rect2D part = view.camera.scissor.value_or(view.camera.viewport);
    const math::Rect2D drawn{whole.x + part.x * whole.width, whole.y + part.y * whole.height, part.width * whole.width, part.height * whole.height};
    return drawn.contains(point) && view.camera.getViewArea(whole).contains(point);
}

bool WorldPointers3D::castInto(const ScreenView& view, const ui::PointerEvent& event, math::Vec2 point) {
    const std::shared_ptr<RenderWorld3D> world = view.world.lock();
    if (!world) {
        return false;
    }

    return world->point(event, view.camera.getRay(point, view.destination), getReach(view));
}

RenderWorld3D::RaycastOptions WorldPointers3D::getReach(const ScreenView& view) const {
    return {.layers = view.camera.layers, .camera = &view.camera, .viewSize = Graphics3DPlugin::getViewSize(*engine, view.camera, view.destination)};
}

// A pointer leaves the parts of the worlds that no view shows under it, or of every world but the one that took it, such as those of a view that another one covers.
void WorldPointers3D::leaveOthers(const RenderWorld3D* taker, std::optional<math::Vec2> point, const ui::PointerEvent& event) {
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

const WorldPointers3D::ScreenView* WorldPointers3D::findView(const Press& press) const {
    const std::shared_ptr<RenderWorld3D> world = press.world.lock();
    const auto last = shown.slots.begin() + static_cast<std::ptrdiff_t>(shown.count);
    const auto view = std::find_if(shown.slots.begin(), last, [&press, &world](const ScreenView& entry) { return entry.order == press.order && entry.world.lock() == world; });
    return world && view != last ? &*view : nullptr;
}

// The press goes on through the view that showed what it pressed, also outside its area, and ends without pressing anything once no view shows that world there. What hears it may draw or take presses of its own, so the view is a copy and the press is up to date before.
std::shared_ptr<RenderWorld3D> WorldPointers3D::continuePress(std::size_t index, const ui::PointerEvent& event, math::Vec2 point) {
    Press& press = presses[index];
    std::shared_ptr<RenderWorld3D> world = press.world.lock();
    const ScreenView* found = findView(press);
    const std::optional<ScreenView> view = found != nullptr ? std::optional(*found) : std::nullopt;
    press.event = event;
    if (view) {
        press.ray = view->camera.getRay(point, view->destination);
    }

    if (!view || event.kind == ui::PointerEvent::Kind::Up || event.kind == ui::PointerEvent::Kind::Cancel) {
        presses.erase(presses.begin() + static_cast<std::ptrdiff_t>(index));
    }

    if (view) {
        static_cast<void>(castInto(*view, event, point));

        // A pen that lifted hovers as another pointer.
        if (world && event.device == ui::PointerEvent::Device::Pen && event.isOnScreen() && (event.kind == ui::PointerEvent::Kind::Up || event.kind == ui::PointerEvent::Kind::Cancel)) {
            ui::PointerEvent leave = event;
            leave.kind = ui::PointerEvent::Kind::Leave;
            static_cast<void>(world->point(leave, {}, {}));
        }
    } else if (world) {
        ui::PointerEvent cancel = event;
        cancel.kind = ui::PointerEvent::Kind::Cancel;
        static_cast<void>(world->point(cancel, {}, {}));
    }

    return world;
}

std::shared_ptr<RenderWorld3D> WorldPointers3D::cast(const ui::PointerEvent& event) {
    using Kind = ui::PointerEvent::Kind;
    followOrigins();
    const math::Vec2 point = engine->getService<graphics::Viewport>().toDesign(event.framebufferPosition);
    const auto press = std::ranges::find_if(presses, [&event](const Press& entry) { return entry.event.device == event.device && entry.event.id == event.id; });
    if (press != presses.end()) {
        return continuePress(static_cast<std::size_t>(press - presses.begin()), event, point);
    }

    // The app may aim with a locked mouse, so only the mouse that hovered before the lock leaves.
    if (event.kind == Kind::Leave || isLocked(event)) {
        if (!isLocked(event) || (hover && hover->device == event.device)) {
            leaveOthers(nullptr, std::nullopt, event);
        }

        return nullptr;
    }

    for (std::size_t index = shown.count; index > 0; --index) {
        const ScreenView view = shown.slots[index - 1];
        if (!covers(view, point) || !castInto(view, event, point)) {
            continue;
        }

        std::shared_ptr<RenderWorld3D> world = view.world.lock();
        if (event.kind == Kind::Down) {
            presses.push_back({.event = event, .world = world, .order = view.order, .ray = view.camera.getRay(point, view.destination)});
        }

        leaveOthers(world.get(), std::nullopt, event);
        return world;
    }

    leaveOthers(nullptr, point, event);
    return nullptr;
}

bool WorldPointers3D::isLocked(const ui::PointerEvent& event) const {
    return event.device == ui::PointerEvent::Device::Mouse && engine->getWindow().getMouseMode() == platform::Window::MouseMode::Locked;
}

bool WorldPointers3D::hear(const ui::PointerEvent& event) {
    using Kind = ui::PointerEvent::Kind;
    const std::shared_ptr<RenderWorld3D> taker = cast(event);
    if (!event.isOnScreen() && event.kind != Kind::Wheel) {
        hover = event.kind != Kind::Leave && !isLocked(event) ? std::optional(event) : std::nullopt;
        holder = taker;
    }

    return taker != nullptr;
}

// A press that its world lost stays with the worlds until the person lets go, so the rest of a drag never turns the camera.
bool WorldPointers3D::isKept(ui::PointerEvent::Kind kind, bool held) const {
    const std::shared_ptr<RenderWorld3D> world = holder.lock();
    if (!world || !hover) {
        return held;
    }

    ui::PointerEvent event = *hover;
    event.kind = kind;
    return world->isUsingPointer(event);
}

bool WorldPointers3D::Pointers::hitTest(math::Vec2) const {
    return false;
}

bool WorldPointers3D::Pointers::handlePointer(const ui::PointerEvent& event) {
    return world.hear(event);
}

bool WorldPointers3D::Pointers::isUsingPointer(bool held) const {
    return world.isKept(ui::PointerEvent::Kind::Move, held);
}

bool WorldPointers3D::Pointers::isUsingWheel(bool held) const {
    return world.isKept(ui::PointerEvent::Kind::Wheel, held);
}

bool WorldPointers3D::Pointers::isUsingPress(const ui::PointerEvent& down) const {
    const auto press = std::ranges::find_if(world.presses, [&down](const Press& entry) { return entry.event.device == down.device && entry.event.id == down.id; });
    const std::shared_ptr<RenderWorld3D> pressed = press != world.presses.end() ? press->world.lock() : nullptr;
    return pressed && pressed->isUsingPointer(down);
}

} // namespace haylen::graphics3d
