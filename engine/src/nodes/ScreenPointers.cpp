#include "haylen/nodes/ScreenPointers.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/platform/Window.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::nodes {

void ScreenPointers::start(core::Engine& owner, ui::Ui& interface, core::Lifetime lifetime) {
    engine = &owner;
    ui = &interface;
    pointers = std::make_shared<Pointers>(*this);
    ui->addLayer(pointers, std::move(lifetime));
}

void ScreenPointers::stop() noexcept {
    if (ui != nullptr) {
        ui->removeLayer(*pointers);
    }

    engine = nullptr;
    ui = nullptr;
    pointers.reset();
    drawing.clear();
    shown.clear();
    presses.clear();
    hover.reset();
    holder.reset();
}

void ScreenPointers::add(std::shared_ptr<PointerView> view) {
    if (ui != nullptr) {
        drawing.push_back(std::move(view));
    }
}

// The views lie from the bottom to the top, in their order and then in the order that they arrived in, so the first one from the end that a point lies in is the one that the person sees there.
void ScreenPointers::settle() {
    if (!std::exchange(drew, false) || ui == nullptr) {
        return;
    }

    std::swap(drawing, shown);
    drawing.clear();
    // clang-format off
    const auto isOver = [](const View& view, const View& other) { return view->getOrder() > other->getOrder(); };
    // clang-format on

    // Few views draw in an order of their own, so each one moves down to its place, which allocates nothing.
    for (std::size_t index = 1; index < shown.size(); ++index) {
        for (std::size_t place = index; place > 0 && isOver(shown[place - 1], shown[place]); --place) {
            std::swap(shown[place - 1], shown[place]);
        }
    }

    followPresses();
    followHover();
}

math::Vec2 ScreenPointers::getPoint(const ui::PointerEvent& event) const {
    return engine->getService<graphics::Viewport>().toDesign(event.framebufferPosition);
}

// A press that aims where it did met nothing new, since what a press does follows its aim alone.
void ScreenPointers::followPresses() {
    for (std::size_t index = 0; index < presses.size(); ++index) {
        ui::PointerEvent move = presses[index].event;
        move.kind = ui::PointerEvent::Kind::Move;
        const math::Vec2 point = getPoint(move);
        const View view = findView(presses[index]);
        if (view == nullptr || view->getAim(point) != presses[index].aim) {
            static_cast<void>(continuePress(index, move, point));
        }
    }
}

// The mouse that a finger drives for the app and a mouse that moved on over a GUI are elsewhere than the last event told, and a GUI that came up under the pointer takes it from the world.
void ScreenPointers::followHover() {
    if (!hover || std::ranges::any_of(presses, [this](const Press& press) { return press.event.device == hover->device; })) {
        return;
    }

    const input::Input& devices = engine->getService<input::Input>();
    const math::Vec2 point = getPoint(*hover);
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

void ScreenPointers::lookUnder(math::Vec2 point) {
    seen.clear();
    for (const View& view : shown) {
        if (view->getWorld() != nullptr && view->covers(point)) {
            seen.push_back(view->look(point));
        }
    }
}

// A pointer leaves what no view shows under it, or everything but the world that took it, such as the nodes of a view that another one covers.
void ScreenPointers::leaveOthers(const PointerWorld* taker, std::optional<math::Vec2> point, const ui::PointerEvent& event) {
    ui::PointerEvent leave = event;
    leave.kind = ui::PointerEvent::Kind::Leave;
    for (std::size_t index = 0; index < shown.size(); ++index) {
        const World world = shown[index]->getWorld();
        if (!world || world.get() == taker || !world->hasPointers()) {
            continue;
        }

        const bool under = point && std::ranges::any_of(shown, [&world, &point](const View& view) { return view->getWorld() == world && view->covers(*point); });
        if (!under) {
            world->dropPointer(leave);
        }
    }
}

ScreenPointers::View ScreenPointers::findView(const Press& press) const {
    const World world = press.world.lock();
    const auto view = std::ranges::find_if(shown, [&press, &world](const View& entry) { return entry->getOrder() == press.order && entry->getWorld() == world; });
    return world && view != shown.end() ? *view : nullptr;
}

// The press goes on through the view that showed what it pressed, also outside its area, and ends without pressing anything once no view shows that world there. What hears it may draw or take presses of its own, so the view stays held and the press is up to date before.
ScreenPointers::World ScreenPointers::continuePress(std::size_t index, const ui::PointerEvent& event, math::Vec2 point) {
    Press& press = presses[index];
    World world = press.world.lock();
    const View view = findView(press);
    const bool ends = event.endsPress(press.button);
    press.event = event;
    if (view) {
        press.aim = view->getAim(point);
    }

    if (!view || ends) {
        presses.erase(presses.begin() + static_cast<std::ptrdiff_t>(index));
    }

    if (view) {
        static_cast<void>(view->cast(event, point));

        // A pen that lifted hovers as another pointer.
        if (world && event.device == ui::PointerEvent::Device::Pen && event.isOnScreen() && ends) {
            ui::PointerEvent leave = event;
            leave.kind = ui::PointerEvent::Kind::Leave;
            world->dropPointer(leave);
        }
    } else if (world) {
        ui::PointerEvent cancel = event;
        cancel.kind = ui::PointerEvent::Kind::Cancel;
        world->dropPointer(cancel);
    }

    return world;
}

ScreenPointers::World ScreenPointers::cast(const ui::PointerEvent& event) {
    using Kind = ui::PointerEvent::Kind;
    for (const View& view : shown) {
        view->follow();
    }

    const math::Vec2 point = getPoint(event);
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

    for (std::size_t index = shown.size(); index > 0; --index) {
        const View view = shown[index - 1];
        if (!view->covers(point) || !view->cast(event, point)) {
            continue;
        }

        World world = view->getWorld();
        if (event.kind == Kind::Down) {
            presses.push_back({.event = event, .world = world, .order = view->getOrder(), .aim = view->getAim(point), .button = event.button});
        }

        leaveOthers(world.get(), std::nullopt, event);
        return world;
    }

    leaveOthers(nullptr, point, event);
    return nullptr;
}

bool ScreenPointers::isLocked(const ui::PointerEvent& event) const {
    return event.device == ui::PointerEvent::Device::Mouse && engine->getWindow().getMouseMode() == platform::Window::MouseMode::Locked;
}

bool ScreenPointers::hear(const ui::PointerEvent& event) {
    using Kind = ui::PointerEvent::Kind;
    const World taker = cast(event);
    if (!event.isOnScreen() && event.kind != Kind::Wheel) {
        hover = event.kind != Kind::Leave && !isLocked(event) ? std::optional(event) : std::nullopt;
        holder = taker;
    }

    return taker != nullptr;
}

// A press that its world lost stays with the worlds until the person lets go, so the rest of a drag never turns the camera.
bool ScreenPointers::isKept(ui::PointerEvent::Kind kind, bool held) const {
    const World world = holder.lock();
    if (!world || !hover) {
        return held;
    }

    ui::PointerEvent event = *hover;
    event.kind = kind;
    return world->isUsingPointer(event);
}

bool ScreenPointers::Pointers::hitTest(math::Vec2) const {
    return false;
}

bool ScreenPointers::Pointers::handlePointer(const ui::PointerEvent& event) {
    return screen.hear(event);
}

bool ScreenPointers::Pointers::isUsingPointer(bool held) const {
    return screen.isKept(ui::PointerEvent::Kind::Move, held);
}

bool ScreenPointers::Pointers::isUsingWheel(bool held) const {
    return screen.isKept(ui::PointerEvent::Kind::Wheel, held);
}

bool ScreenPointers::Pointers::isUsingPress(const ui::PointerEvent& down) const {
    const auto press = std::ranges::find_if(screen.presses, [&down](const Press& entry) { return entry.event.device == down.device && entry.event.id == down.id; });
    const World pressed = press != screen.presses.end() ? press->world.lock() : nullptr;
    return pressed && pressed->isUsingPointer(down);
}

} // namespace haylen::nodes
