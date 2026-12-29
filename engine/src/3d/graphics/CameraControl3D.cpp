#include "haylen/3d/graphics/CameraControl3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <limits>
#include <span>
#include <stdexcept>

#include "haylen/input/Input.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

CameraControl3D::Input CameraControl3D::readInput(const input::Input& devices, const ReadOptions& options, float deltaTime) {
    Input result{};

    if (!devices.isScrollCaptured()) {
        result.zoom += devices.getMouseScroll().y;
        if (result.zoom != 0.0F) {
            focus(result, options.view, devices.getMousePosition());
        }
    }

    // A pointer that the UI holds belongs to the UI, so the controls read only the wheel, the keys and the gamepads then.
    if (!devices.isPointerCaptured()) {
        // One finger rotates, and two fingers pan by the move of their middle and zoom by the change of their spread. The mouse steers only while no finger is down, since a finger drives the mouse too in an app that asks for `input.touchAsMouse`. The frame in which the last finger or a button lets go still takes the way that it went, which is the whole of a quick swipe in an app of slow frames.
        const std::span<const input::Touch> touches = devices.getTouches();
        const bool lifted = std::ranges::none_of(touches, &input::Touch::isActive);
        std::array<const input::Touch*, 2> fingers{};
        std::size_t count = 0;
        for (const input::Touch& touch : touches) {
            const bool counts = touch.isActive() || (lifted && touch.phase == input::TouchPhase::Ended);
            if (counts && count < fingers.size()) {
                fingers[count] = &touch;
            }
            count += counts ? 1U : 0U;
        }

        if (count == 0) {
            const math::Vec2 drag = devices.getMouseDelta();
            const auto holds = [&devices](input::MouseButton button) { return devices.isMouseDown(button) || devices.isMouseReleased(button); };
            if (options.rotateWithoutButton || holds(input::MouseButton::Left)) {
                result.rotate = result.rotate + drag;
            }
            if (holds(input::MouseButton::Right) || holds(input::MouseButton::Middle)) {
                result.pan = result.pan + drag;
            }
        } else if (count == 1) {
            result.rotate = result.rotate + (fingers[0]->position - fingers[0]->previousPosition);
        } else if (count == 2) {
            const math::Vec2 middle = (fingers[0]->position + fingers[1]->position) * 0.5F;
            const math::Vec2 previousMiddle = (fingers[0]->previousPosition + fingers[1]->previousPosition) * 0.5F;
            const float spread = math::Vec2::distance(fingers[0]->position, fingers[1]->position);
            const float previousSpread = math::Vec2::distance(fingers[0]->previousPosition, fingers[1]->previousPosition);
            result.pan = result.pan + (middle - previousMiddle);
            if (previousSpread > 0.0F && spread > 0.0F) {
                result.zoom += std::log2(spread / previousSpread) * 4.0F;
                focus(result, options.view, middle);
            }
        }
    }

    // clang-format off
    const auto axis = [&devices](input::Key positive, input::Key alternative, input::Key negative, input::Key otherNegative) {
        const float forward = devices.isKeyDown(positive) || devices.isKeyDown(alternative) ? 1.0F : 0.0F;
        const float backward = devices.isKeyDown(negative) || devices.isKeyDown(otherNegative) ? 1.0F : 0.0F;
        return forward - backward;
    };
    // clang-format on

    result.move = {axis(input::Key::D, input::Key::Right, input::Key::A, input::Key::Left), axis(input::Key::E, input::Key::E, input::Key::Q, input::Key::Q), axis(input::Key::S, input::Key::Down, input::Key::W, input::Key::Up)};
    result.roll = axis(input::Key::C, input::Key::C, input::Key::Z, input::Key::Z);
    result.fast = devices.isKeyDown(input::Key::LeftShift) || devices.isKeyDown(input::Key::RightShift);

    // The pad of a gamepad and the arrows of a TV remote move, the left stick moves, the right stick rotates and the triggers zoom.
    const std::size_t pad = options.gamepad;
    const math::Vec2 leftStick = devices.getGamepadStick(pad, input::GamepadStick::Left);
    const math::Vec2 rightStick = devices.getGamepadStick(pad, input::GamepadStick::Right);
    const float padX = (devices.isGamepadDown(pad, input::GamepadButton::DpadRight) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::DpadLeft) ? 1.0F : 0.0F);
    const float padY = (devices.isGamepadDown(pad, input::GamepadButton::DpadDown) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::DpadUp) ? 1.0F : 0.0F);
    result.move.x = std::clamp(result.move.x + leftStick.x + padX, -1.0F, 1.0F);
    result.move.z = std::clamp(result.move.z + leftStick.y + padY, -1.0F, 1.0F);
    const float shoulders = (devices.isGamepadDown(pad, input::GamepadButton::RightShoulder) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::LeftShoulder) ? 1.0F : 0.0F);
    result.roll = std::clamp(result.roll + shoulders, -1.0F, 1.0F);
    result.rotate = result.rotate + rightStick * (options.stickSpeed * deltaTime);
    const float triggers = devices.getGamepadAxis(pad, input::GamepadAxis::RightTrigger) - devices.getGamepadAxis(pad, input::GamepadAxis::LeftTrigger);
    result.zoom += triggers * options.triggerZoom * deltaTime;
    result.fast = result.fast || devices.isGamepadDown(pad, input::GamepadButton::LeftStick);
    return result;
}

// A point outside the view, such as the pointer over a view beside it, sends the zoom nowhere but toward the target.
void CameraControl3D::focus(Input& input, const std::optional<math::Rect2D>& view, math::Vec2 point) noexcept {
    if (!view || view->width <= 0.0F || view->height <= 0.0F) {
        return;
    }

    const math::Vec2 share{(point.x - view->x) / view->width, (point.y - view->y) / view->height};
    if (share.x >= 0.0F && share.x <= 1.0F && share.y >= 0.0F && share.y <= 1.0F) {
        input.focus = share;
        input.aspect = view->width / view->height;
    }
}

float CameraControl3D::getFramingDistance(const Camera3D& camera, const math::Sphere3D& sphere, float aspect, float padding) {
    if (!(std::isfinite(aspect) && aspect > 0.0F) || !(std::isfinite(sphere.radius) && sphere.radius > 0.0F)) {
        throw std::invalid_argument("Framing needs an aspect and a radius that are finite numbers above 0.");
    }
    if (!(std::isfinite(padding) && padding >= 0.0F)) {
        throw std::invalid_argument("The padding of framing must be a finite number of 0 or more.");
    }

    // The narrower of the two angles of the view decides, so the sphere fits both ways.
    const float vertical = camera.getVerticalFieldOfView(aspect);
    const float horizontal = 2.0F * std::atan(std::tan(vertical * 0.5F) * aspect);
    const float narrow = std::min(vertical, horizontal);
    return sphere.radius * (1.0F + padding) / std::sin(narrow * 0.5F);
}

// The camera stands where each edge of the area, turned into tangents of the angles of the view, touches the box: along each axis the two edges meet the box at one depth, the axis that needs the greater depth decides it, and the other axis keeps the box in its middle.
CameraControl3D::Framing CameraControl3D::getFraming(const Camera3D& camera, const math::Box3D& box, float aspect, const FramingOptions& options) {
    const math::Vec3 size = box.getSize();
    const bool finite = std::isfinite(box.min.x) && std::isfinite(box.min.y) && std::isfinite(box.min.z) && std::isfinite(box.max.x) && std::isfinite(box.max.y) && std::isfinite(box.max.z);
    if (!finite || box.isEmpty() || size.getLength() <= 0.0F) {
        throw std::invalid_argument("Framing needs a box with a size, whose corners are finite numbers.");
    }

    const math::Rect2D& area = options.area;
    const bool inside = area.x >= 0.0F && area.y >= 0.0F && area.width > 0.0F && area.height > 0.0F && area.x + area.width <= 1.0F + kAreaTolerance && area.y + area.height <= 1.0F + kAreaTolerance;
    if (!inside) {
        throw std::invalid_argument("The area of framing must lie inside the view, from 0 to 1 along each axis, with a width and a height above 0.");
    }

    if (!(options.padding >= 0.0F && options.padding < 0.5F)) {
        throw std::invalid_argument("The padding of framing must be a number from 0 up to below 0.5, the share of the area kept clear on each side.");
    }

    // The middle of the area in clip space, with y up, and the half spans of the area with its padding in tangents.
    const float tangentY = std::tan(camera.getVerticalFieldOfView(aspect) * 0.5F);
    const float tangentX = tangentY * aspect;
    const float middleX = (area.x + area.width * 0.5F) * 2.0F - 1.0F;
    const float middleY = 1.0F - (area.y + area.height * 0.5F) * 2.0F;
    const float spanX = tangentX * area.width * (1.0F - 2.0F * options.padding);
    const float spanY = tangentY * area.height * (1.0F - 2.0F * options.padding);

    const math::Vec3 right = camera.getRight();
    const math::Vec3 up = camera.getUp();
    const math::Vec3 back = -camera.getForward();
    float highX = -std::numeric_limits<float>::infinity();
    float lowX = std::numeric_limits<float>::infinity();
    float highY = -std::numeric_limits<float>::infinity();
    float lowY = std::numeric_limits<float>::infinity();
    for (int corner = 0; corner < 8; ++corner) {
        const math::Vec3 point{(corner & 1) != 0 ? box.max.x : box.min.x, (corner & 2) != 0 ? box.max.y : box.min.y, (corner & 4) != 0 ? box.max.z : box.min.z};
        const float alongX = math::Vec3::dot(point, right);
        const float alongY = math::Vec3::dot(point, up);
        const float alongBack = math::Vec3::dot(point, back);
        highX = std::max(highX, alongX + spanX * alongBack);
        lowX = std::min(lowX, alongX - spanX * alongBack);
        highY = std::max(highY, alongY + spanY * alongBack);
        lowY = std::min(lowY, alongY - spanY * alongBack);
    }

    const float depth = std::max((highX - lowX) / (2.0F * spanX), (highY - lowY) / (2.0F * spanY));
    const math::Vec3 position = right * ((highX + lowX) * 0.5F) + up * ((highY + lowY) * 0.5F) + back * depth;
    const float distance = math::Vec3::dot(position - box.getCenter(), back);

    const Camera3D::Edges edges{.left = std::atan(tangentX * (-1.0F - middleX)), .right = std::atan(tangentX * (1.0F - middleX)), .bottom = std::atan(tangentY * (-1.0F - middleY)), .top = std::atan(tangentY * (1.0F - middleY))};
    return {.target = position - back * distance, .distance = distance, .position = position, .edges = edges};
}

float CameraControl3D::getBlend(float smoothing, float deltaTime) noexcept {
    return smoothing > 0.0F ? 1.0F - std::exp(-deltaTime / smoothing) : 1.0F;
}

// A blend of 1 takes the goal at once, and otherwise the step toward the goal rounds to nothing once the value lies within the rounding of the goal, and the value then takes the goal, which it keeps in every later frame.
float CameraControl3D::ease(float value, float goal, float blend) noexcept {
    if (blend >= 1.0F) {
        return goal;
    }

    const float next = value + (goal - value) * blend;
    return next == value ? goal : next;
}

math::Vec2 CameraControl3D::ease(math::Vec2 value, math::Vec2 goal, float blend) noexcept {
    return {ease(value.x, goal.x, blend), ease(value.y, goal.y, blend)};
}

math::Vec3 CameraControl3D::ease(math::Vec3 value, math::Vec3 goal, float blend) noexcept {
    return {ease(value.x, goal.x, blend), ease(value.y, goal.y, blend), ease(value.z, goal.z, blend)};
}

// A blend of 1 takes the goal at once, and otherwise a turn measures how far it lies from its goal by the squared distance of the quaternions on the side of the goal that it lies on, which stays exact for turns that nearly meet, so every step either brings the turn strictly closer or lands it on the goal, where the normalization of a step would otherwise keep moving it.
math::Quat CameraControl3D::ease(const math::Quat& value, const math::Quat& goal, float blend) noexcept {
    if (value == goal || blend >= 1.0F) {
        return goal;
    }

    const math::Quat next = math::Quat::slerp(value, goal, blend);
    return getGap(next, goal) < getGap(value, goal) ? next : goal;
}

float CameraControl3D::getGap(const math::Quat& turn, const math::Quat& goal) noexcept {
    const float side = math::Quat::dot(turn, goal) < 0.0F ? -1.0F : 1.0F;
    return math::Vec4::distanceSquared({turn.x, turn.y, turn.z, turn.w}, {goal.x * side, goal.y * side, goal.z * side, goal.w * side});
}

math::Quat CameraControl3D::getTurn(float yaw, float pitch) {
    return math::Quat::fromAxisAngle(math::Vec3::up(), yaw) * math::Quat::fromAxisAngle(math::Vec3::right(), pitch);
}

math::Vec2 CameraControl3D::getAngles(const math::Quat& turn) noexcept {
    const math::Vec3 forward = turn.rotate(math::Vec3::forward());
    const float yaw = std::atan2(-forward.x, -forward.z);
    const float pitch = std::asin(std::clamp(forward.y, -1.0F, 1.0F));
    return {yaw, pitch};
}

void CameraControl3D::checkFrame(const Input& input, float deltaTime) {
    if (!(std::isfinite(deltaTime) && deltaTime >= 0.0F)) {
        throw std::invalid_argument("The time of an update of a camera control must be a finite number of seconds of 0 or more.");
    }

    if (!input.rotate.isFinite() || !input.pan.isFinite() || !std::isfinite(input.zoom) || !input.move.isFinite() || !std::isfinite(input.roll)) {
        throw std::invalid_argument("The rotation, the pan, the zoom, the move and the roll that a camera control takes must be finite.");
    }

    if (input.focus && !(input.focus->isFinite() && std::isfinite(input.aspect) && input.aspect > 0.0F)) {
        throw std::invalid_argument("The focus of the zoom of a camera control must be finite, with the aspect of the view, a finite number above 0.");
    }
}

void CameraControl3D::checkAmount(float value, const char* what) {
    if (!(std::isfinite(value) && value >= 0.0F)) {
        throw std::invalid_argument(std::format("The {} of a camera control must be a finite number of 0 or more.", what));
    }
}

void CameraControl3D::checkZoomShare(float value) {
    if (!(value >= 0.0F && value < 1.0F)) {
        throw std::invalid_argument("The zoom speed of an orbit or a follow control must be a share of the distance from 0 to below 1.");
    }
}

} // namespace haylen::graphics3d
