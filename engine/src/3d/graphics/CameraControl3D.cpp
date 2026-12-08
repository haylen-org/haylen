#include "haylen/3d/graphics/CameraControl3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

#include "haylen/input/Input.hpp"

namespace haylen::graphics3d {

CameraControl3D::Input CameraControl3D::readInput(const input::Input& devices, const ReadOptions& options, float deltaTime) {
    Input result{};

    // A pointer that the UI holds belongs to the UI, so the controls read only the keys and the gamepads then.
    if (!devices.isPointerCaptured()) {
        const math::Vec2 drag = devices.getMouseDelta();
        if (options.rotateWithoutButton || devices.isMouseDown(input::MouseButton::Left)) {
            result.rotate = result.rotate + drag;
        }
        if (devices.isMouseDown(input::MouseButton::Right) || devices.isMouseDown(input::MouseButton::Middle)) {
            result.pan = result.pan + drag;
        }
        result.zoom += devices.getMouseScroll().y;

        // One finger rotates, and two fingers pan by the move of their middle and zoom by the change of their spread.
        std::array<const input::Touch*, 2> fingers{};
        std::size_t count = 0;
        for (const input::Touch& touch : devices.getTouches()) {
            if (touch.isActive() && count < fingers.size()) {
                fingers[count] = &touch;
            }
            count += touch.isActive() ? 1U : 0U;
        }

        if (count == 1) {
            result.rotate = result.rotate + (fingers[0]->position - fingers[0]->previousPosition);
        } else if (count == 2) {
            const math::Vec2 middle = (fingers[0]->position + fingers[1]->position) * 0.5F;
            const math::Vec2 previousMiddle = (fingers[0]->previousPosition + fingers[1]->previousPosition) * 0.5F;
            const float spread = math::Vec2::distance(fingers[0]->position, fingers[1]->position);
            const float previousSpread = math::Vec2::distance(fingers[0]->previousPosition, fingers[1]->previousPosition);
            result.pan = result.pan + (middle - previousMiddle);
            if (previousSpread > 0.0F && spread > 0.0F) {
                result.zoom += std::log2(spread / previousSpread) * 4.0F;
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
    result.fast = devices.isKeyDown(input::Key::LeftShift) || devices.isKeyDown(input::Key::RightShift);

    // The pad of a gamepad and the arrows of a TV remote move, the left stick moves, the right stick rotates and the triggers zoom.
    const std::size_t pad = options.gamepad;
    const math::Vec2 leftStick = devices.getGamepadStick(pad, false);
    const math::Vec2 rightStick = devices.getGamepadStick(pad, true);
    const float padX = (devices.isGamepadDown(pad, input::GamepadButton::DpadRight) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::DpadLeft) ? 1.0F : 0.0F);
    const float padY = (devices.isGamepadDown(pad, input::GamepadButton::DpadDown) ? 1.0F : 0.0F) - (devices.isGamepadDown(pad, input::GamepadButton::DpadUp) ? 1.0F : 0.0F);
    result.move.x = std::clamp(result.move.x + leftStick.x + padX, -1.0F, 1.0F);
    result.move.z = std::clamp(result.move.z + leftStick.y + padY, -1.0F, 1.0F);
    result.rotate = result.rotate + rightStick * (options.stickSpeed * deltaTime);
    const float triggers = devices.getGamepadAxis(pad, input::GamepadAxis::RightTrigger) - devices.getGamepadAxis(pad, input::GamepadAxis::LeftTrigger);
    result.zoom += triggers * options.triggerZoom * deltaTime;
    result.fast = result.fast || devices.isGamepadDown(pad, input::GamepadButton::LeftStick);
    return result;
}

float CameraControl3D::getFramingDistance(const Camera3D& camera, const math::Sphere& sphere, float aspect, float padding) {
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

float CameraControl3D::getBlend(float smoothing, float deltaTime) noexcept {
    return smoothing > 0.0F ? 1.0F - std::exp(-deltaTime / smoothing) : 1.0F;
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

void CameraControl3D::checkAmount(float value, const char* what) {
    if (!(std::isfinite(value) && value >= 0.0F)) {
        throw std::invalid_argument(std::format("The {} of a camera control must be a finite number of 0 or more.", what));
    }
}

} // namespace haylen::graphics3d
