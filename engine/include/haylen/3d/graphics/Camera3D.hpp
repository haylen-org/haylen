#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// A 3D camera at a position in meters, turned by a rotation, which looks along its negative z axis with y up. Its view covers the viewport, a part of the destination it draws into, and the projection takes the aspect of that part every time it is asked, so a window that changes size or density never stretches the view. The fields take any value, and the methods that use them throw `std::invalid_argument` with a sentence for a value they cannot use.
class Camera3D final {
  public:
    // A perspective with a field of view, an orthographic view of a size in meters, or a frustum whose edges are angles of their own, such as the view of one eye of a headset.
    enum class Projection : std::uint8_t {
        Perspective,
        Orthographic,
        Frustum,
    };

    // The axis that keeps the field of view, the orthographic size and the sensor of a physical camera while the aspect changes, with the other axis following the aspect.
    enum class FovAxis : std::uint8_t {
        Vertical,
        Horizontal,
    };

    // What the view holds before it draws: the clear color and the farthest depth, the farthest depth over what the destination holds, or what the view drew last.
    enum class Clear : std::uint8_t {
        Color,
        Depth,
        None,
    };

    // The edges of a frustum projection as angles from the direction the camera looks along, negative to the left and below.
    struct Edges {
        float left = -math::Math::kPi / 4.0F;
        float right = math::Math::kPi / 4.0F;
        float bottom = -math::Math::kPi / 4.0F;
        float top = math::Math::kPi / 4.0F;
    };

    // A camera of the real world: the focal length of its lens and the size of its sensor in millimeters, which give the field of view, and the f-number of its aperture, the seconds its shutter stays open and its sensitivity, which give its exposure. The defaults are a lens of 50 mm on a full frame sensor at f/16, 1/100 s and ISO 100, which exposes a scene under the sun.
    struct Physical {
        float focalLength = 50.0F;
        math::Vec2 sensor{36.0F, 24.0F};
        float aperture = 16.0F;
        float shutterTime = 0.01F;
        float iso = 100.0F;

        // Returns the exposure value at ISO 100 of the settings. Throws `std::invalid_argument` as `check` does.
        [[nodiscard]] float getEv100() const;

        // Throws `std::invalid_argument` for a setting that is not a finite number above 0.
        void check() const;
    };

    math::Vec3 position{};
    math::Quat rotation = math::Quat::identity();
    Projection projection = Projection::Perspective;

    // The angle the view spans along the axis of `fovAxis`, in radians.
    float fieldOfView = math::Math::kPi / 3.0F;
    FovAxis fovAxis = FovAxis::Vertical;

    // The meters an orthographic view spans along the axis of `fovAxis`.
    float orthographicSize = 10.0F;
    Edges edges{};

    // The distances in meters from the camera of the nearest and farthest things it draws. A perspective takes a far plane at infinity.
    float nearPlane = 0.1F;
    float farPlane = 1000.0F;

    // The physical camera whose lens gives the field of view of a perspective and whose settings give the exposure, in place of `fieldOfView` and `exposure`.
    std::optional<Physical> physical{};

    // The factor that light takes on its way to the screen when no physical camera gives one.
    float exposure = 1.0F;

    // A plane of the world that replaces the near plane, so nothing in front of the camera and behind the plane draws, such as the world behind a mirror or a portal. The plane faces away from the camera, which lies behind it.
    std::optional<math::Plane> obliquePlane{};

    // The part of the destination the view covers, and the part outside which it draws nothing, from (0, 0) at the top-left to (1, 1) at the bottom-right. The scissor is the viewport when it has none.
    math::Rect viewport{0.0F, 0.0F, 1.0F, 1.0F};
    std::optional<math::Rect> scissor{};

    // The layers the camera sees, as bits that the layers of what it draws share.
    std::uint32_t layers = 0xFFFFFFFFU;
    Clear clear = Clear::Color;
    math::Color clearColor = math::Color::black();

    // The offset of the view in pixels, right and down, which an antialiasing that gathers samples over frames changes every frame.
    math::Vec2 jitter{};

    // Turns the camera to look at the point with its up axis as close to `up` as it can. Throws `std::invalid_argument` for a point at the position of the camera or an up axis along the view.
    void lookAt(math::Vec3 target, math::Vec3 up = math::Vec3::up());

    [[nodiscard]] math::Vec3 getForward() const noexcept;
    [[nodiscard]] math::Vec3 getRight() const noexcept;
    [[nodiscard]] math::Vec3 getUp() const noexcept;

    // The placement of the camera in the world, and its inverse, which takes the world into the space of the camera.
    [[nodiscard]] math::Mat4 getWorldMatrix() const noexcept;
    [[nodiscard]] math::Mat4 getViewMatrix() const noexcept;

    // Returns the angle that a perspective spans from its bottom to its top in a view of the aspect, from its field of view or its physical camera.
    [[nodiscard]] float getVerticalFieldOfView(float aspect) const;

    // Returns the exposure that light takes on its way to the screen, from the physical camera when it has one.
    [[nodiscard]] float getAppliedExposure() const;

    // Returns the projection of a view of the size in pixels, with the range and direction of depth of the graphics API, the oblique plane and the jitter.
    [[nodiscard]] math::Mat4 getProjectionMatrix(math::Vec2 size, math::Mat4::DepthRange depthRange, bool reversedDepth) const;

    // Returns the area that the view covers in a destination, in the units of the destination, such as the design units of the screen or the pixels of a render target.
    [[nodiscard]] math::Rect getViewArea(const math::Rect& destination) const;

    // Returns where a point of the world lands in the destination, in its units, with the distance in meters in front of the camera, which is negative behind it.
    [[nodiscard]] math::Vec3 project(math::Vec3 point, const math::Rect& destination) const;

    // Returns the point of the world that lands on a point of the destination, in its units, at the distance in meters in front of the camera.
    [[nodiscard]] math::Vec3 unproject(math::Vec2 point, float depth, const math::Rect& destination) const;

    // Returns the ray that the camera sees through a point of the destination, in its units, from the near plane and without an end, such as what lies under the pointer.
    [[nodiscard]] math::Ray3D getRay(math::Vec2 point, const math::Rect& destination) const;

    // The checks of the fields that the methods use, which throw `std::invalid_argument` with a sentence that names the field.
    static void checkFieldOfView(float value);
    static void checkOrthographicSize(float value);
    static void checkExposure(float value);
    static void checkPart(const math::Rect& value);

  private:
    // Returns the projection of the aspect without the oblique plane and the jitter, with depth from 0 at the near plane to 1 at the far plane, which places points of the view.
    [[nodiscard]] math::Mat4 getPlainProjection(float aspect) const;
    [[nodiscard]] math::Mat4 makeProjection(float aspect, math::Mat4::DepthRange depthRange, bool reversedDepth) const;
    [[nodiscard]] static math::Vec2 toDevice(math::Vec2 point, const math::Rect& area);
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Camera3D::Projection> {
    using Value = haylen::graphics3d::Camera3D::Projection;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"perspective", Value::Perspective}, {"orthographic", Value::Orthographic}, {"frustum", Value::Frustum}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::FovAxis> {
    using Value = haylen::graphics3d::Camera3D::FovAxis;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::graphics3d::Camera3D::Clear> {
    using Value = haylen::graphics3d::Camera3D::Clear;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"color", Value::Color}, {"depth", Value::Depth}, {"none", Value::None}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
