#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics {
class Device;
} // namespace haylen::graphics

namespace haylen::graphics3d {

class Renderer3D;

// The view gizmo in a corner of the view of a camera, which shows how the camera turns: a ball on a short line for each axis of the world in the colors of the transform gizmo and a smaller ball for each negative axis, turning with the camera. A tap on a ball names the axis, which `OrbitControl3D::lookFrom` turns an orbit to, so the camera looks along it at the target. It draws through a render world and an orthographic camera of its own over the corner of the view, and hands the app where each ball lies on the screen, so the app writes the names of the axes with its own text.
class ViewGizmo3D final {
  public:
    enum class Corner : std::uint8_t {
        TopLeft,
        TopRight,
        BottomLeft,
        BottomRight,
    };

    // The radius of the ball of a positive axis and of a negative one, and the radius of a line, in meters of the world of the gizmo, whose balls lie 1 meter from its center.
    static constexpr float kBallRadius = 0.24F;
    static constexpr float kNegativeRadius = 0.17F;
    static constexpr float kLineRadius = 0.035F;

    // The share of its color that the ball of a negative axis keeps.
    static constexpr float kNegativeShade = 0.55F;

    // The corner, the side of the square of the gizmo and its gap from the edges of the view in units of the destination, and the reach around a ball of a finger, beyond the ball itself.
    struct Options {
        Corner corner = Corner::TopRight;
        float size = 96.0F;
        float margin = 12.0F;
        float touchReach = 10.0F;

        // Throws `std::invalid_argument` for a size that is not a finite number above 0, or a margin or a reach that is not a finite number of 0 or more.
        void check() const;
    };

    // A ball as the view shows it: the direction of its axis in the world, its point in the destination, its depth toward the eye from -1 to 1, its radius in units of the destination, its color, its name, such as `x` or `-x`, and whether it is a positive axis.
    struct Axis {
        math::Vec3 direction{};
        math::Vec2 point{};
        float depth = 0.0F;
        float radius = 0.0F;
        math::Color color{};
        std::string_view label{};
        bool positive = true;
    };

    // Throws as `Options::check` does.
    ViewGizmo3D(graphics::Device& device, const Options& options);
    ~ViewGizmo3D();

    ViewGizmo3D(const ViewGizmo3D&) = delete;
    ViewGizmo3D& operator=(const ViewGizmo3D&) = delete;

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }

    // Throws as `Options::check` does.
    void setOptions(const Options& value);

    // Turns the gizmo with the camera and draws it over the corner of its view in the destination.
    void render(Renderer3D& renderer, const Camera3D& camera, const math::Rect& destination);

    // The balls as the gizmo shows them over the view of the camera in the destination, from the farthest to the nearest.
    [[nodiscard]] std::span<const Axis> getAxes(const Camera3D& camera, const math::Rect& destination);

    // The direction of the axis whose ball lies under a point of the destination, the nearest to the eye where balls overlap, with the wider reach of a finger for a touch, or nothing.
    [[nodiscard]] std::optional<math::Vec3> pick(const Camera3D& camera, const math::Rect& destination, math::Vec2 point, bool touch);

    // The camera that draws the gizmo, which follows the camera that `render` takes.
    [[nodiscard]] const Camera3D& getCamera() const noexcept {
        return camera;
    }

  private:
    // The camera of the gizmo over the corner of the view of a camera in the destination, looking at its center from 3 meters with the turn of that camera.
    void follow(const Camera3D& followed, const math::Rect& destination);
    void prepare();

    graphics::Device& device;
    Options options;
    std::shared_ptr<RenderWorld3D> world;
    Camera3D camera{};
    Mesh3D sphere{};
    Mesh3D line{};
    Material3D material{};
    std::array<Axis, 6> axes{};
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::ViewGizmo3D::Corner> {
    using Value = haylen::graphics3d::ViewGizmo3D::Corner;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"topLeft", Value::TopLeft}, {"topRight", Value::TopRight}, {"bottomLeft", Value::BottomLeft}, {"bottomRight", Value::BottomRight}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
