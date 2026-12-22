#include "haylen/graphics/Gizmo.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <string>

#include "graphics/TransformHandle.hpp"
#include "haylen/input/Input.hpp"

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
    handles.reserve(kParts.size());
    for (const TransformHandle::Part part : kParts) {
        handles.push_back(std::make_shared<TransformHandle>(*this, part));
    }
}

Gizmo::~Gizmo() = default;

Gizmo::Input Gizmo::readInput(const input::Input& devices, const ReadOptions& readOptions) {
    Input result{};
    if (!devices.isPointerCaptured()) {
        for (const input::Touch& touch : devices.getTouches()) {
            if (touch.isActive()) {
                result.pointer = touch.position;
                result.down = true;
                result.touch = true;
                break;
            }
        }

        if (!result.touch) {
            result.pointer = devices.getMousePosition();
            result.down = devices.isMouseDown(input::MouseButton::Left);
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
    cancel();
    options = value;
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
    cancel();
    options.space = value;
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

    for (const std::shared_ptr<GizmoHandle>& other : handles) {
        if (other->getName() == handle->getName()) {
            throw std::invalid_argument("Another handle of the gizmo takes the name \"" + std::string(handle->getName()) + "\". Give each handle a name of its own.");
        }
    }

    handles.push_back(std::move(handle));
}

bool Gizmo::removeHandle(const GizmoHandle& handle) {
    for (std::size_t index = core::EnumNames<TransformHandle::Part>::kNames.size(); index < handles.size(); ++index) {
        if (handles[index].get() != &handle) {
            continue;
        }

        cancel();
        handles.erase(handles.begin() + static_cast<std::ptrdiff_t>(index));
        focus = 0;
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
GizmoHandle* Gizmo::hit(const GizmoView& view, const math::Ray3D& ray, bool touch) const {
    const GizmoHandle::Context context = getContext(view);
    if (context.unit <= 0.0F) {
        return nullptr;
    }

    const float reach = touch ? options.touchHitRadius : options.hitRadius;
    GizmoHandle* nearest = nullptr;
    float nearestDistance = reach;
    for (const std::shared_ptr<GizmoHandle>& handle : handles) {
        if (handle->getOpacity(context) <= 0.0F) {
            continue;
        }

        const std::optional<float> distance = handle->getDistance(context, ray);
        if (distance && *distance <= nearestDistance) {
            nearest = handle.get();
            nearestDistance = *distance;
        }
    }

    return nearest;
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
    if (steering) {
        release();
    }

    GizmoHandle* handle = hit(view, ray, touch);
    if (handle == nullptr) {
        return false;
    }

    held = handle;
    hovered = handle;
    focusShown = false;
    handle->begin(getContext(view), ray, false);
    return true;
}

bool Gizmo::press(const GizmoView& view, math::Vec2 point, bool touch) {
    return press(view, view.getRay(point), touch);
}

bool Gizmo::drag(const GizmoView& view, const math::Ray3D& ray) {
    if (held == nullptr || steering) {
        return false;
    }

    return held->drag(getContext(view), ray);
}

bool Gizmo::drag(const GizmoView& view, math::Vec2 point) {
    return drag(view, view.getRay(point));
}

void Gizmo::release() {
    if (held != nullptr) {
        held->end();
    }

    held = nullptr;
    steering = false;
}

void Gizmo::cancel() noexcept {
    if (held != nullptr) {
        held->end();
    }

    held = nullptr;
    hovered = nullptr;
    steering = false;
}

// The focus skips the handles that hide, so the keys and sticks never pick a handle that the person cannot see.
void Gizmo::focusNext(const GizmoView& view, int step) {
    if (held != nullptr || handles.empty()) {
        return;
    }

    const GizmoHandle::Context context = getContext(view);
    const auto count = static_cast<std::ptrdiff_t>(handles.size());
    const std::ptrdiff_t direction = step < 0 ? -1 : 1;
    auto index = static_cast<std::ptrdiff_t>(focus);
    for (std::ptrdiff_t tried = 0; tried < count; ++tried) {
        index = ((index + direction) % count + count) % count;
        if (handles[static_cast<std::size_t>(index)]->getOpacity(context) > 0.0F) {
            focus = static_cast<std::size_t>(index);
            focusShown = true;
            return;
        }
    }
}

GizmoHandle* Gizmo::getFocus() const noexcept {
    return focus < handles.size() ? handles[focus].get() : nullptr;
}

bool Gizmo::steer(const GizmoView& view, math::Vec2 travel) {
    const GizmoHandle::Context context = getContext(view);
    if (!steering) {
        if (held != nullptr) {
            return false;
        }

        // A focus on a handle that hides in this mode moves to the first handle that shows.
        if (focus >= handles.size() || handles[focus]->getOpacity(context) <= 0.0F) {
            focus = handles.size() - 1;
            focusNext(view, 1);
        }

        GizmoHandle* handle = getFocus();
        const std::optional<math::Vec2> grab = handle != nullptr && handle->getOpacity(context) > 0.0F ? handle->getGrabPoint(context) : std::nullopt;
        if (!grab) {
            return false;
        }

        held = handle;
        steering = true;
        focusShown = true;
        steerPoint = *grab;
        handle->begin(context, view.getRay(steerPoint), true);
    }

    steerPoint = steerPoint + travel;
    return held->drag(context, view.getRay(steerPoint));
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

    // A press grabs the handle under it, its moves drag the handle, and its end lets go, while a pointer that is up hovers.
    bool changed = false;
    const bool pressed = input.down && !pointerDown;
    const bool released = !input.down && pointerDown;
    const std::optional<math::Ray3D> ray = getRay(view, input);
    pointerDown = input.down;
    if (pressed && ray) {
        press(view, *ray, input.touch);
    } else if (input.down && ray && held != nullptr && !steering) {
        changed = drag(view, *ray);
    } else if (released && held != nullptr && !steering) {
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
    for (const std::shared_ptr<GizmoHandle>& handle : handles) {
        const float opacity = handle->getOpacity(context);
        if (opacity <= 0.0F) {
            continue;
        }

        GizmoHandle::State state = GizmoHandle::State::Idle;
        if (held != nullptr) {
            state = held == handle.get() ? GizmoHandle::State::Held : GizmoHandle::State::Dimmed;
        } else if (hovered == handle.get() || focused == handle.get()) {
            state = GizmoHandle::State::Hovered;
        }

        handle->draw(context, state, opacity, pieces);
    }
}

} // namespace haylen::graphics
