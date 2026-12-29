#include "haylen/graphics/Gizmo.hpp"

#include <algorithm>
#include <cmath>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>

#include "graphics/TransformHandle.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/Touch.hpp"
#include "haylen/input/TouchPhase.hpp"

namespace haylen::graphics {

void Gizmo::Options::check() const {
    if (!modes.move && !modes.rotate && !modes.scale) {
        throw std::invalid_argument("A gizmo needs at least one of the modes \"move\", \"rotate\" and \"scale\".");
    }

    const bool offered = (mode == GizmoMode::Move && modes.move) || (mode == GizmoMode::Rotate && modes.rotate) || (mode == GizmoMode::Scale && modes.scale);
    if (!offered) {
        throw std::invalid_argument("The mode of a gizmo must be one of the modes it offers.");
    }
    if (!(std::isfinite(size) && size > 0.0F) || !(std::isfinite(hitRadius) && hitRadius > 0.0F) || !(std::isfinite(touchHitRadius) && touchHitRadius > 0.0F) || !(std::isfinite(steerSpeed) && steerSpeed > 0.0F)) {
        throw std::invalid_argument("The size, the reach of the handles and the speed of steering of a gizmo must be finite numbers above 0.");
    }
    if (!(std::isfinite(snap.move) && snap.move >= 0.0F) || !(std::isfinite(snap.rotate) && snap.rotate >= 0.0F) || !(std::isfinite(snap.scale) && snap.scale >= 0.0F)) {
        throw std::invalid_argument("The steps of the snapping of a gizmo must be finite numbers of 0 or more.");
    }
}

// The handles of the transform come first, in the order of their parts, so the keys and sticks pick them in that order.
Gizmo::Gizmo(const Options& value) : options(value) {
    options.check();
    constexpr auto kParts = core::EnumNames<TransformHandle::Part>::values();
    Handles parts;
    parts.reserve(kParts.size());
    for (const TransformHandle::Part part : kParts) {
        parts.push_back(std::make_shared<TransformHandle>(*this, part));
    }
    handles = std::make_shared<const Handles>(std::move(parts));
}

Gizmo::~Gizmo() = default;

Gizmo::Input Gizmo::readInput(const input::Input& devices, const ReadOptions& readOptions) {
    Input result{};
    if (!devices.isPointerCaptured()) {
        const std::span<const input::Touch> touches = devices.getTouches();
        const auto active = std::ranges::find_if(touches, &input::Touch::isActive);
        const input::Touch* finger = active != touches.end() ? &*active : nullptr;
        if (finger == nullptr && !touches.empty() && touches.front().phase == input::TouchPhase::Ended) {
            finger = &touches.front();
        }

        if (finger != nullptr) {
            result.pointer = finger->position;
            result.down = finger->isActive();
            result.touch = true;
            result.reported = finger->reported;
            result.start = finger->began ? std::optional(finger->startPosition) : std::nullopt;
        } else {
            const input::Touch* press = devices.findMousePress();
            result.pointer = devices.getMousePosition();
            result.down = devices.isMouseDown(input::MouseButton::Left);
            result.reported = devices.isMouseReported();
            result.start = press != nullptr && press->began && press->phase != input::TouchPhase::Cancelled ? std::optional(press->startPosition) : std::nullopt;
        }
    }

    if (devices.isKeyPressed(input::Key::W)) {
        result.mode = GizmoMode::Move;
    } else if (devices.isKeyPressed(input::Key::E)) {
        result.mode = GizmoMode::Rotate;
    } else if (devices.isKeyPressed(input::Key::R)) {
        result.mode = GizmoMode::Scale;
    }

    const std::size_t pad = readOptions.gamepad;
    result.toggleSpace = devices.isKeyPressed(input::Key::T);
    result.nextHandle = devices.isKeyPressed(input::Key::Q) || devices.isGamepadPressed(pad, input::GamepadButton::West);
    result.nextMode = devices.isGamepadPressed(pad, input::GamepadButton::North);
    result.snap = devices.isKeyDown(input::Key::LeftControl) || devices.isKeyDown(input::Key::RightControl);

    const float keysX = (devices.isKeyDown(input::Key::Right) ? 1.0F : 0.0F) - (devices.isKeyDown(input::Key::Left) ? 1.0F : 0.0F);
    const float keysY = (devices.isKeyDown(input::Key::Down) ? 1.0F : 0.0F) - (devices.isKeyDown(input::Key::Up) ? 1.0F : 0.0F);
    const float padX = (devices.isGamepadDown(pad, input::GamepadButton::DpadRight) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::DpadLeft) ? 1.0F : 0.0F);
    const float padY = (devices.isGamepadDown(pad, input::GamepadButton::DpadDown) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::DpadUp) ? 1.0F : 0.0F);
    const math::Vec2 stick = devices.getGamepadStick(pad, input::GamepadStick::Left);
    result.steer = {std::clamp(keysX + padX + stick.x, -1.0F, 1.0F), std::clamp(keysY + padY + stick.y, -1.0F, 1.0F)};
    return result;
}

void Gizmo::setOptions(const Options& value) {
    value.check();
    options = value;
    cancel();
}

void Gizmo::setMode(GizmoMode value) {
    if (!isOffered(value)) {
        throw std::invalid_argument("A gizmo shows only a mode that it offers.");
    }

    Options next = options;
    next.mode = value;
    setOptions(next);
}

bool Gizmo::isOffered(GizmoMode value) const noexcept {
    switch (value) {
    case GizmoMode::Move:
        return options.modes.move;
    case GizmoMode::Rotate:
        return options.modes.rotate;
    case GizmoMode::Scale:
        break;
    }

    return options.modes.scale;
}

void Gizmo::nextMode() {
    constexpr std::array<GizmoMode, 3> kOrder{GizmoMode::Move, GizmoMode::Rotate, GizmoMode::Scale};
    const auto current = static_cast<std::size_t>(options.mode);
    for (std::size_t step = 1; step <= kOrder.size(); ++step) {
        const GizmoMode candidate = kOrder[(current + step) % kOrder.size()];
        if (isOffered(candidate)) {
            setMode(candidate);
            return;
        }
    }
}

void Gizmo::setSpace(Space value) {
    options.space = value;
    cancel();
}

void Gizmo::setTransform(const math::Transform3D& value) {
    const bool finite = value.position.isFinite() && value.scale.isFinite() && std::isfinite(value.rotation.x) && std::isfinite(value.rotation.y) && std::isfinite(value.rotation.z) && std::isfinite(value.rotation.w);
    if (!finite) {
        throw std::invalid_argument("The transform of a gizmo needs finite numbers.");
    }
    if (value.scale.x == 0.0F || value.scale.y == 0.0F || value.scale.z == 0.0F) {
        throw std::invalid_argument("The scale of the transform of a gizmo cannot be 0 on an axis.");
    }

    transform = value;
}

void Gizmo::addHandle(std::shared_ptr<GizmoHandle> handle) {
    if (!handle) {
        throw std::invalid_argument("A gizmo needs a handle to add.");
    }

    for (const std::shared_ptr<GizmoHandle>& other : *handles) {
        if (other->getName() == handle->getName()) {
            throw std::invalid_argument("Another handle of the gizmo takes the name \"" + std::string(handle->getName()) + "\". Give each handle a name of its own.");
        }
    }

    Handles next = *handles;
    next.push_back(std::move(handle));
    handles = std::make_shared<const Handles>(std::move(next));
}

bool Gizmo::removeHandle(const GizmoHandle& handle) {
    for (std::size_t index = core::EnumNames<TransformHandle::Part>::kNames.size(); index < handles->size(); ++index) {
        if ((*handles)[index].get() != &handle) {
            continue;
        }

        Handles next = *handles;
        next.erase(next.begin() + static_cast<std::ptrdiff_t>(index));
        handles = std::make_shared<const Handles>(std::move(next));
        focus = 0;
        cancel();
        return true;
    }

    return false;
}

GizmoHandle::Context Gizmo::getContext(const GizmoView& view) const {
    const float unit = view.getUnitLength(transform.position);
    const bool snapped = isSnapping();
    return {
        .view = &view,
        .mode = options.mode,
        .origin = transform.position,
        .axes = options.space == Space::Local ? transform.rotation : math::Quat::identity(),
        .rotation = transform.rotation,
        .size = options.size * unit,
        .unit = unit,
        .moveStep = snapped ? options.snap.move : 0.0F,
        .rotateStep = snapped ? options.snap.rotate : 0.0F,
        .scaleStep = snapped ? options.snap.scale : 0.0F,
    };
}

// A handle that hides takes no press, and among the handles within reach the nearest wins.
std::shared_ptr<GizmoHandle> Gizmo::find(const GizmoView& view, const math::Ray3D& ray, bool touch) const {
    const GizmoHandle::Context context = getContext(view);
    if (context.unit <= 0.0F) {
        return nullptr;
    }

    const float reach = touch ? options.touchHitRadius : options.hitRadius;
    const std::shared_ptr<const Handles> list = handles;
    std::shared_ptr<GizmoHandle> nearest;
    float nearestDistance = reach;
    for (const std::shared_ptr<GizmoHandle>& handle : *list) {
        if (handle->getOpacity(context) <= 0.0F) {
            continue;
        }

        const std::optional<float> distance = handle->getDistance(context, ray);
        if (distance && *distance <= nearestDistance) {
            nearest = handle;
            nearestDistance = *distance;
        }
    }

    return std::ranges::find(*handles, nearest) != handles->end() ? nearest : nullptr;
}

GizmoHandle* Gizmo::hit(const GizmoView& view, const math::Ray3D& ray, bool touch) const {
    return find(view, ray, touch).get();
}

GizmoHandle* Gizmo::hit(const GizmoView& view, math::Vec2 point, bool touch) const {
    return hit(view, view.getRay(point), touch);
}

void Gizmo::hover(const GizmoView& view, const std::optional<math::Ray3D>& ray, bool touch) {
    hovered = ray ? hit(view, *ray, touch) : nullptr;
    if (hovered != nullptr) {
        focusShown = false;
    }
}

bool Gizmo::press(const GizmoView& view, const math::Ray3D& ray, bool touch) {
    release();
    const std::shared_ptr<GizmoHandle> handle = find(view, ray, touch);
    if (handle == nullptr) {
        return false;
    }

    hovered = handle.get();
    focusShown = false;
    hold(handle, view, ray, false);
    return true;
}

bool Gizmo::press(const GizmoView& view, math::Vec2 point, bool touch) {
    heldPoint = point;
    return press(view, view.getRay(point), touch);
}

bool Gizmo::drag(const GizmoView& view, const math::Ray3D& ray) {
    const std::shared_ptr<GizmoHandle> handle = held;
    if (handle == nullptr || steering) {
        return false;
    }

    return handle->drag(getContext(view), ray);
}

// A point from before the window changed tells nothing of where the pointer is in the new one, so the drag waits for the next report and starts again from it. An app that hands its points without telling whether they were reported waits for another point in the new area.
bool Gizmo::drag(const GizmoView& view, math::Vec2 point, bool reported) {
    const bool moved = std::exchange(heldPoint, point) != point;
    if (held == nullptr || steering) {
        return false;
    }

    if (!reported) {
        heldAway = true;
        return false;
    }

    if (!heldAway && view.getArea() == heldArea) {
        return drag(view, view.getRay(point));
    }

    if (heldAway || moved) {
        holdAgain(view, view.getRay(point));
    }

    return false;
}

void Gizmo::hold(const std::shared_ptr<GizmoHandle>& handle, const GizmoView& view, const math::Ray3D& ray, bool steered) {
    held = handle;
    heldArea = view.getArea();
    heldAway = false;
    steering = steered;
    handle->begin(getContext(view), ray, steered);
}

// A handle may remove itself as its drag ends, and then nothing starts again.
void Gizmo::holdAgain(const GizmoView& view, const math::Ray3D& ray) {
    const std::shared_ptr<GizmoHandle> handle = held;
    const bool steered = steering;
    release();
    if (std::ranges::find(*handles, handle) != handles->end()) {
        hold(handle, view, ray, steered);
    }
}

void Gizmo::release() {
    steering = false;
    if (const std::shared_ptr<GizmoHandle> handle = std::exchange(held, nullptr)) {
        handle->end();
    }
}

void Gizmo::cancel() {
    hovered = nullptr;
    release();
}

// The focus skips the handles that hide, so the keys and sticks never pick a handle that the person cannot see.
void Gizmo::focusNext(const GizmoView& view, int step) {
    if (held != nullptr) {
        return;
    }

    const GizmoHandle::Context context = getContext(view);
    const std::shared_ptr<const Handles> list = handles;
    const auto count = static_cast<std::ptrdiff_t>(list->size());
    const std::ptrdiff_t direction = step < 0 ? -1 : 1;
    auto index = static_cast<std::ptrdiff_t>(focus);
    for (std::ptrdiff_t tried = 0; tried < count; ++tried) {
        index = ((index + direction) % count + count) % count;
        if ((*list)[static_cast<std::size_t>(index)]->getOpacity(context) > 0.0F) {
            focus = static_cast<std::size_t>(index);
            focusShown = true;
            return;
        }
    }
}

GizmoHandle* Gizmo::getFocus() const noexcept {
    return focus < handles->size() ? (*handles)[focus].get() : nullptr;
}

bool Gizmo::steer(const GizmoView& view, math::Vec2 travel) {
    const GizmoHandle::Context context = getContext(view);
    if (!steering) {
        if (held != nullptr) {
            return false;
        }

        // A focus on a handle that hides in this mode moves to the first handle that shows.
        const std::shared_ptr<const Handles> list = handles;
        if (focus >= list->size() || (*list)[focus]->getOpacity(context) <= 0.0F) {
            focus = list->size() - 1;
            focusNext(view, 1);
        }

        const std::shared_ptr<GizmoHandle> handle = focus < handles->size() ? (*handles)[focus] : nullptr;
        const std::optional<math::Vec2> grab = handle != nullptr && handle->getOpacity(context) > 0.0F ? handle->getGrabPoint(context) : std::nullopt;
        if (!grab) {
            return false;
        }

        focusShown = true;
        steerPoint = *grab;
        hold(handle, view, view.getRay(steerPoint), true);
    } else if (view.getArea() != heldArea) {
        const std::optional<math::Vec2> grab = held->getGrabPoint(context);
        if (!grab) {
            release();
            return false;
        }

        steerPoint = *grab;
        holdAgain(view, view.getRay(steerPoint));
    }

    // A handle may end the drag as it begins, such as by changing the mode.
    const std::shared_ptr<GizmoHandle> handle = held;
    steerPoint = steerPoint + travel;
    return handle != nullptr && handle->drag(context, view.getRay(steerPoint));
}

bool Gizmo::update(const GizmoView& view, const Input& input, float deltaTime) {
    snapHeld = input.snap;
    if (held == nullptr) {
        if (input.mode && isOffered(*input.mode)) {
            setMode(*input.mode);
        } else if (input.nextMode) {
            nextMode();
        }
        if (input.toggleSpace) {
            setSpace(options.space == Space::World ? Space::Local : Space::World);
        }
        if (input.nextHandle) {
            focusNext(view, 1);
        }
    }

    // A press grabs the handle under the place where it went down, its moves drag the handle, and its end lets go, all in one frame for a press that ended before the frame came, while a pointer that is up hovers.
    bool changed = false;
    const bool ended = !input.down && (pointerDown || input.start);
    const bool pressed = !std::exchange(pointerDown, input.down) && (input.down || input.start);
    const std::optional<math::Ray3D> ray = getRay(view, input);
    if (pressed && input.ray) {
        press(view, *input.ray, input.touch);
    } else if (pressed && input.pointer) {
        press(view, input.start.value_or(*input.pointer), input.touch);
    }

    const bool follows = input.start || (input.down && !pressed);
    if (follows && ray && held != nullptr && !steering) {
        changed = input.ray ? drag(view, *input.ray) : drag(view, *input.pointer, input.reported);
    }

    if (ended && held != nullptr && !steering) {
        release();
    }

    if (!input.down) {
        hover(view, ray, input.touch);
    }

    const math::Vec2 travel = input.steer * (options.steerSpeed * deltaTime);
    if (!travel.isZero() && (held == nullptr || steering)) {
        changed = steer(view, travel) || changed;
    } else if (steering && input.steer.isZero()) {
        release();
    }

    layout(view);
    return changed;
}

std::optional<math::Ray3D> Gizmo::getRay(const GizmoView& view, const Input& input) {
    if (input.ray) {
        return input.ray;
    }
    if (input.pointer) {
        return view.getRay(*input.pointer);
    }

    return std::nullopt;
}

void Gizmo::layout(const GizmoView& view) {
    pieces.clear();
    const GizmoHandle::Context context = getContext(view);
    if (context.unit <= 0.0F) {
        return;
    }

    const GizmoHandle* focused = focusShown ? getFocus() : nullptr;
    const std::shared_ptr<const Handles> list = handles;
    for (const std::shared_ptr<GizmoHandle>& handle : *list) {
        const float opacity = handle->getOpacity(context);
        if (opacity <= 0.0F) {
            continue;
        }

        GizmoHandle::State state = GizmoHandle::State::Idle;
        if (held != nullptr) {
            state = held == handle ? GizmoHandle::State::Held : GizmoHandle::State::Dimmed;
        } else if (hovered == handle.get() || focused == handle.get()) {
            state = GizmoHandle::State::Hovered;
        }

        handle->draw(context, state, opacity, pieces);
    }
}

} // namespace haylen::graphics
