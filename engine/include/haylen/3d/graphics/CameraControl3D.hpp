#pragma once

#include <cstddef>
#include <optional>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::input {
class Input;
}

namespace haylen::graphics3d {

// Moves a camera from the input of each frame, which `readInput` gathers from the mouse, touch, the keyboard, gamepads and TV remotes alike, so a control never asks which device moved it. The engine offers `OrbitControl3D`, `FlyControl3D`, `FollowControl3D` and `RailControl3D`, and a plugin adds a control of its own by deriving from this class, which every part of the engine moves cameras through.
class CameraControl3D {
  public:
    // The input of one frame: the rotation and the pan in points of the screen, as a pointer drags them, the steps of zoom, positive toward the target, the move along the right, up and back axes of the camera and the roll to its right from -1 to 1 each, the point of the view that the zoom goes toward, from (0, 0) at its top-left to (1, 1) at its bottom-right, or none for a zoom toward the target, with the aspect of the view, whether the person asks to go faster, and whether the system asks for less motion, which stills the motion that a control adds by itself, such as the bob of a walk.
    struct Input {
        math::Vec2 rotate{};
        math::Vec2 pan{};
        float zoom = 0.0F;
        math::Vec3 move{};
        float roll = 0.0F;
        std::optional<math::Vec2> focus{};
        float aspect = 1.0F;
        bool fast = false;
        bool reducedMotion = false;
    };

    // The gamepad that steers, whether the mouse rotates without a button, as it does while the app holds the pointer for a look in the first person, the points per second that a stick held all the way turns into, the steps of zoom per second of a trigger held all the way, and the rectangle of the view in points of the screen, which sends the zoom of the wheel and of a pinch toward the pointer or the middle of the fingers. A pointer or a wheel that the UI holds moves no control.
    struct ReadOptions {
        std::size_t gamepad = 0;
        bool rotateWithoutButton = false;
        float stickSpeed = 600.0F;
        float triggerZoom = 4.0F;
        std::optional<math::Rect2D> view{};
    };

    CameraControl3D() = default;
    CameraControl3D(const CameraControl3D&) = delete;
    CameraControl3D& operator=(const CameraControl3D&) = delete;
    virtual ~CameraControl3D() = default;

    // Takes the place and the turn of the camera as its own, so the control starts where the camera is.
    virtual void attach(const Camera3D& camera) = 0;

    // Moves the camera by the input of the frame over its time in seconds. Every control of the engine throws `std::invalid_argument` as `checkFrame` does.
    virtual void update(Camera3D& camera, const Input& input, float deltaTime) = 0;

    // Moves the points of the world that the control keeps, such as its target and its position, to an origin moved by the offset. The camera moves with `Camera3D::shiftOrigin`.
    virtual void shiftOrigin(const math::DVec3& offset) = 0;

    // Gathers the input of the frame: a left drag, or the mouse alone with `rotateWithoutButton`, or one finger rotates, a right or middle drag or two fingers pan, the wheel and a pinch zoom, the keys W, A, S and D or the arrows with Q and E move, Z and C or the shoulder buttons roll, either Shift goes faster, the left stick of the gamepad and its pad move, the right stick rotates, the triggers zoom and the left stick pressed goes faster.
    [[nodiscard]] static Input readInput(const input::Input& devices, const ReadOptions& options, float deltaTime);

    // The distance from the center of the sphere at which a perspective camera in a view of the aspect sees the whole sphere with the padding around it, a share of its radius, such as to frame what a person selected. Throws `std::invalid_argument` for an aspect or a radius that is not a finite number above 0, or padding that is not a finite number of 0 or more.
    [[nodiscard]] static float getFramingDistance(const Camera3D& camera, const math::Sphere3D& sphere, float aspect, float padding);

    // Where a camera stands to frame a box: the point on the direction it looks along at the depth of the middle of the box, its distance from there, its position, and the edges of a frustum projection whose middle is the middle of the area, so a control that orbits the target keeps the box in the area.
    struct Framing {
        math::Vec3 target;
        float distance = 0.0F;
        math::Vec3 position;
        Camera3D::Edges edges;
    };

    // The part of the view that the box fills, from (0, 0) at the top-left to (1, 1) at the bottom-right, such as the part of a view beside a panel, and the share of its width and height kept clear on each side.
    struct FramingOptions {
        math::Rect2D area{0.0F, 0.0F, 1.0F, 1.0F};
        float padding = 0.05F;
    };

    // Frames the box in the area of a view of the aspect with the turn of the camera and its field of view, from `fieldOfView` and `fovAxis` or its physical camera, whatever its projection, so a camera that took the edges of an earlier framing frames again. Every corner of the box lies inside the area with its padding, and the box touches the area along the axis that limits it and stays in its middle along the other. Throws `std::invalid_argument` for an aspect that is not a finite number above 0, a box without a size or with a corner that is not finite, an area outside the view or without a size, or padding outside 0 up to 0.5.
    [[nodiscard]] static Framing getFraming(const Camera3D& camera, const math::Box3D& box, float aspect, const FramingOptions& options);

  protected:
    // How far past the edge of the view an area of framing may end, which covers the rounding of an area measured in pixels and divided by the size of the view.
    static constexpr float kAreaTolerance = 1.0e-5F;

    // The share of the way to its goal that a value smoothed over the time in seconds moves in a frame of the time, which closes the same share each second at any frame rate, and all of it without smoothing.
    [[nodiscard]] static float getBlend(float smoothing, float deltaTime) noexcept;

    // Moves a value the share of the blend of the way to its goal, and lands on the goal once a step no longer brings it closer, so a smoothed value reaches its goal in a bounded number of frames and then holds it exactly. A camera that nothing moves thus stays the same from frame to frame, which the effects that gather the frames of a still view need.
    [[nodiscard]] static float ease(float value, float goal, float blend) noexcept;
    [[nodiscard]] static math::Vec2 ease(math::Vec2 value, math::Vec2 goal, float blend) noexcept;
    [[nodiscard]] static math::Vec3 ease(math::Vec3 value, math::Vec3 goal, float blend) noexcept;
    [[nodiscard]] static math::Quat ease(const math::Quat& value, const math::Quat& goal, float blend) noexcept;

    // The turn of a camera that looks along the yaw around `y` and the pitch above the horizon, in radians, and the angles of a turn.
    [[nodiscard]] static math::Quat getTurn(float yaw, float pitch);
    [[nodiscard]] static math::Vec2 getAngles(const math::Quat& turn) noexcept;

    // Throws `std::invalid_argument` for a time that is not a finite number of 0 or more, for an input that is not finite and for a focus without an aspect that is a finite number above 0, before the control keeps any of it.
    static void checkFrame(const Input& input, float deltaTime);

    // Throws `std::invalid_argument` for a value that is not a finite number of 0 or more, which the sentence names.
    static void checkAmount(float value, const char* what);

    // Throws `std::invalid_argument` for a zoom speed that is not a share from 0 to below 1 of the distance, which a step of zoom takes.
    static void checkZoomShare(float value);

  private:
    // Sends the zoom of the input toward the point of the screen when it lies in the view.
    static void focus(Input& input, const std::optional<math::Rect2D>& view, math::Vec2 point) noexcept;

    // The squared distance of a turn from its goal on the side of the goal that the turn lies on.
    [[nodiscard]] static float getGap(const math::Quat& turn, const math::Quat& goal) noexcept;
};

} // namespace haylen::graphics3d
