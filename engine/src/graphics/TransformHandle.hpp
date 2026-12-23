#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/graphics/Gizmo.hpp"
#include "haylen/graphics/GizmoDrag.hpp"
#include "haylen/graphics/GizmoHandle.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Transform3D.hpp"

namespace haylen::graphics {

// One handle of the transform of a `Gizmo`: an arrow, a square of a plane or the dot of the center that moves the target, a ring that rotates it, or a handle of an axis or the cube of the center that scales it. Its sizes are shares of the size of the gizmo, and its lines keep their thickness in units of the destination.
class TransformHandle final : public GizmoHandle {
  public:
    enum class Part : std::uint8_t {
        MoveX,
        MoveY,
        MoveZ,
        MoveYZ,
        MoveZX,
        MoveXY,
        MoveView,
        RotateX,
        RotateY,
        RotateZ,
        RotateView,
        ScaleX,
        ScaleY,
        ScaleZ,
        ScaleUniform,
    };

    // The opacity of the guide line along a held axis.
    static constexpr float kGuideOpacity = 0.45F;

    // The shares of the size of the gizmo: where an axis starts and ends, the length and radius of the head of an arrow, the middle and half side of the square of a plane, the radius of the dot of the center, the radii of the rings of the axes and of the view, where the handle of a scale ends and the half side of its cube and of the cube of the center, and the length of the guide line on each side.
    static constexpr float kAxisStart = 0.2F;
    static constexpr float kAxisEnd = 1.0F;
    static constexpr float kHeadLength = 0.2F;
    static constexpr float kHeadRadius = 0.065F;
    static constexpr float kPlaneMiddle = 0.32F;
    static constexpr float kPlaneHalf = 0.1F;
    static constexpr float kDotRadius = 0.075F;
    static constexpr float kRingRadius = 0.8F;
    static constexpr float kViewRingRadius = 1.0F;
    static constexpr float kScaleEnd = 0.85F;
    static constexpr float kCubeHalf = 0.055F;
    static constexpr float kCenterCubeHalf = 0.08F;
    static constexpr float kGuideLength = 8.0F;

    // The radius of a line and of the tube of a ring in units of the destination, and the smallest scale that a drag leaves on an axis.
    static constexpr float kLineRadius = 1.25F;
    static constexpr float kTubeRadius = 1.5F;
    static constexpr float kMinScale = 1.0e-3F;

    TransformHandle(Gizmo& gizmo, Part part);

    [[nodiscard]] std::string_view getName() const noexcept override;
    [[nodiscard]] float getOpacity(const Context& context) const override;
    [[nodiscard]] std::optional<float> getDistance(const Context& context, const math::Ray3D& ray) const override;
    [[nodiscard]] std::optional<math::Vec2> getGrabPoint(const Context& context) const override;
    void begin(const Context& context, const math::Ray3D& ray, bool steered) override;
    bool drag(const Context& context, const math::Ray3D& ray) override;
    void end() override;
    void draw(const Context& context, State state, float opacity, std::vector<GizmoPiece>& pieces) const override;

    [[nodiscard]] Part getPart() const noexcept {
        return part;
    }

  private:
    enum class Kind : std::uint8_t {
        Axis,
        Plane,
        Center,
        Ring,
    };

    // The state of a drag where it started.
    struct Start {
        math::Transform3D transform{};
        math::Ray3D ray{};
        math::Vec3 axis{};
        math::Vec3 first{};
        math::Vec3 second{};
        float size = 1.0F;
        float sizeUnits = 1.0F;
    };

    [[nodiscard]] GizmoMode getMode() const noexcept;
    [[nodiscard]] Kind getKind() const noexcept;

    // The index of the axis of an axis, a ring or a scale, or of the axis at right angles to a plane.
    [[nodiscard]] int getAxisIndex() const noexcept;
    [[nodiscard]] bool isEnabled() const noexcept;
    [[nodiscard]] static float scaleBy(float value, float factor, float step) noexcept;
    [[nodiscard]] static bool hasAxis(const Gizmo::Axes& axes, int index) noexcept;

    // The direction of the axis of the handle in the world, by the axes of the space or, for a scale, of the target.
    [[nodiscard]] math::Vec3 getAxis(const Context& context, int index) const noexcept;

    // The two axes that span the plane of a square.
    [[nodiscard]] std::pair<math::Vec3, math::Vec3> getPlaneAxes(const Context& context) const noexcept;

    // The distance in units of the destination from a ray to the square of a plane, 0 where the ray goes through it.
    [[nodiscard]] std::optional<float> getPlaneDistance(const Context& context, const math::Ray3D& ray) const;

    [[nodiscard]] math::Vec3 getRingAxis(const Context& context) const;
    [[nodiscard]] float getRingRadius(const Context& context) const noexcept;

    bool dragMove(const Context& context, const math::Ray3D& ray);
    bool dragScale(const Context& context, const math::Ray3D& ray);

    // The unit shapes placed along a segment, at a point, around an axis or across two axes.
    [[nodiscard]] static math::Mat4 placeAlong(math::Vec3 from, math::Vec3 to, float radius) noexcept;
    [[nodiscard]] static math::Mat4 placeAt(math::Vec3 center, const math::Quat& rotation, float radius) noexcept;
    [[nodiscard]] static math::Mat4 placeAround(math::Vec3 center, math::Vec3 axis, float radius) noexcept;
    [[nodiscard]] static math::Mat4 placeAcross(math::Vec3 center, math::Vec3 first, math::Vec3 second, float half) noexcept;

    [[nodiscard]] static bool isSame(const math::Transform3D& first, const math::Transform3D& second) noexcept;

    Gizmo& gizmo;
    Part part;
    Start start{};
    GizmoDrag::Turn turn{};
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::TransformHandle::Part> : EnumTable<haylen::graphics::TransformHandle::Part> {
    static constexpr std::array<Entry, 15> kNames{{{"moveX", Value::MoveX}, {"moveY", Value::MoveY}, {"moveZ", Value::MoveZ}, {"moveYZ", Value::MoveYZ}, {"moveZX", Value::MoveZX}, {"moveXY", Value::MoveXY}, {"moveView", Value::MoveView}, {"rotateX", Value::RotateX}, {"rotateY", Value::RotateY}, {"rotateZ", Value::RotateZ}, {"rotateView", Value::RotateView}, {"scaleX", Value::ScaleX}, {"scaleY", Value::ScaleY}, {"scaleZ", Value::ScaleZ}, {"scaleUniform", Value::ScaleUniform}}};
};

} // namespace haylen::core
