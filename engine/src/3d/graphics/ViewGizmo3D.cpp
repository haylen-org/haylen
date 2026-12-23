#include "haylen/3d/graphics/ViewGizmo3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "haylen/3d/graphics/Gizmo3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/graphics/GizmoHandle.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

void ViewGizmo3D::Options::check() const {
    if (!(std::isfinite(size) && size > 0.0F)) {
        throw std::invalid_argument("The size of a view gizmo must be a finite number above 0.");
    }
    if (!(std::isfinite(margin) && margin >= 0.0F) || !(std::isfinite(touchReach) && touchReach >= 0.0F)) {
        throw std::invalid_argument("The margin and the reach of a finger of a view gizmo must be finite numbers of 0 or more.");
    }
}

ViewGizmo3D::ViewGizmo3D(graphics::Device& graphicsDevice, const Options& value) : device(graphicsDevice), options(value), world(std::make_shared<RenderWorld3D>()) {
    options.check();
    camera.projection = Camera3D::Projection::Orthographic;
    camera.orthographicSize = 2.0F * (1.0F + kBallRadius) + 0.1F;
    camera.nearPlane = 0.5F;
    camera.farPlane = 6.0F;
    camera.clear = Camera3D::Clear::Depth;
    camera.post.toneMapping = "none";
}

ViewGizmo3D::~ViewGizmo3D() = default;

void ViewGizmo3D::setOptions(const Options& value) {
    value.check();
    options = value;
}

void ViewGizmo3D::follow(const Camera3D& followed, const math::Rect2D& destination) {
    const math::Rect2D area = followed.getViewArea(destination);
    const float side = std::min({options.size, area.width, area.height});
    const bool left = options.corner == Corner::TopLeft || options.corner == Corner::BottomLeft;
    const bool top = options.corner == Corner::TopLeft || options.corner == Corner::TopRight;
    const float x = left ? area.x + options.margin : area.x + area.width - options.margin - side;
    const float y = top ? area.y + options.margin : area.y + area.height - options.margin - side;
    camera.viewport = {(x - destination.x) / destination.width, (y - destination.y) / destination.height, side / destination.width, side / destination.height};
    camera.scissor = std::nullopt;
    camera.rotation = followed.getOrientation();
    camera.position = camera.rotation.rotate(math::Vec3::forward()) * -3.0F;
}

// The six balls and three lines are instances of two meshes in one unlit material, tinted with the colors of the axes.
void ViewGizmo3D::prepare() {
    if (material.isValid()) {
        return;
    }

    sphere = Mesh3D::create(device, Primitives3D::sphere({.radius = 1.0F, .widthSegments = 24, .heightSegments = 12, .tangents = false}), {.contour = false});
    const math::Mat4 standUp = math::Mat4::compose({0.0F, 0.0F, 0.5F}, math::Quat::fromAxisAngle(math::Vec3::right(), math::Math::kHalfPi), {1.0F, 1.0F, 1.0F});
    const MeshData3D cylinder = Primitives3D::cylinder({.topRadius = 1.0F, .bottomRadius = 1.0F, .height = 1.0F, .radialSegments = 12, .heightSegments = 1, .capped = true, .tangents = false});
    line = Mesh3D::create(device, MeshTools3D::merge(std::span(&cylinder, 1), std::span(&standUp, 1)), {.contour = false});

    Material3D::Options surface{};
    surface.model = Material3D::Model::Unlit;
    material = Material3D::create(surface);

    const std::array<math::Vec3, 3> directions{math::Vec3::right(), math::Vec3::up(), math::Vec3{0.0F, 0.0F, 1.0F}};
    for (std::size_t axis = 0; axis < directions.size(); ++axis) {
        const math::Vec3 direction = directions[axis];
        const math::Color color = graphics::GizmoHandle::kAxisColors[axis];
        const math::Color shaded{color.r * kNegativeShade, color.g * kNegativeShade, color.b * kNegativeShade, 1.0F};
        const math::Quat turn = math::Quat::between(math::Vec3{0.0F, 0.0F, 1.0F}, direction);

        RenderWorld3D::InstanceOptions instance{};
        instance.materials = {material};
        instance.castsShadows = false;
        instance.mesh = line;
        instance.tint = color;
        instance.transform = math::Mat4::compose({}, turn, {kLineRadius, kLineRadius, 1.0F - kBallRadius});
        world->add(instance);

        instance.mesh = sphere;
        instance.transform = math::Mat4::compose(direction, math::Quat::identity(), {kBallRadius, kBallRadius, kBallRadius});
        world->add(instance);

        instance.tint = shaded;
        instance.transform = math::Mat4::compose(direction * -1.0F, math::Quat::identity(), {kNegativeRadius, kNegativeRadius, kNegativeRadius});
        world->add(instance);
    }
}

void ViewGizmo3D::render(Renderer3D& renderer, const Camera3D& followed, const math::Rect2D& destination) {
    prepare();
    follow(followed, destination);
    renderer.render(world, camera);
}

std::span<const ViewGizmo3D::Axis> ViewGizmo3D::getAxes(const Camera3D& followed, const math::Rect2D& destination) {
    follow(followed, destination);
    const graphics::GizmoView view = Gizmo3D::getView(camera, destination);
    const float unitsPerMeter = std::min(view.getArea().width, view.getArea().height) / camera.orthographicSize;
    const math::Vec3 toEye = camera.rotation.rotate(math::Vec3::forward()) * -1.0F;
    constexpr std::array<std::string_view, 6> kLabels{"x", "-x", "y", "-y", "z", "-z"};
    const std::array<math::Vec3, 3> directions{math::Vec3::right(), math::Vec3::up(), math::Vec3{0.0F, 0.0F, 1.0F}};
    for (std::size_t index = 0; index < axes.size(); ++index) {
        const bool positive = index % 2 == 0;
        const math::Vec3 direction = directions[index / 2] * (positive ? 1.0F : -1.0F);
        const math::Color color = graphics::GizmoHandle::kAxisColors[index / 2];
        axes[index] = {
            .direction = direction,
            .point = view.project(direction).value_or(view.getArea().getCenter()),
            .depth = math::Vec3::dot(direction, toEye),
            .radius = (positive ? kBallRadius : kNegativeRadius) * unitsPerMeter,
            .color = positive ? color : math::Color{color.r * kNegativeShade, color.g * kNegativeShade, color.b * kNegativeShade, 1.0F},
            .label = kLabels[index],
            .positive = positive,
        };
    }

    std::ranges::sort(axes, {}, &Axis::depth);
    return axes;
}

std::optional<math::Vec3> ViewGizmo3D::pick(const Camera3D& followed, const math::Rect2D& destination, math::Vec2 point, bool touch) {
    const std::span<const Axis> shown = getAxes(followed, destination);
    const float reach = touch ? options.touchReach : 0.0F;
    for (auto axis = shown.rbegin(); axis != shown.rend(); ++axis) {
        if (math::Vec2::distance(axis->point, point) <= axis->radius + reach) {
            return axis->direction;
        }
    }

    return std::nullopt;
}

} // namespace haylen::graphics3d
