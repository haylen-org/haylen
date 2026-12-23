#include "3d/graphics/BillboardInstance3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

#include "3d/graphics/FrustumCut3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Geometry3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Triangle3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// A thing that keeps its size on the screen covers more of the world the farther it lies, so no sphere of the world holds it and it draws in every view of its layers.
void BillboardInstance3D::show(RenderWorld3D& world, const Billboard3D& billboard, RenderWorld3D::InstanceOptions options) {
    options.layers = billboard.layers;
    options.castsShadows = billboard.castsShadows;
    options.visible = billboard.visible;
    options.culled = !billboard.screenSize;
    if (!instance) {
        instance = world.add(options);
        return;
    }

    // The mesh of a text moves its vertices in place, so its instance takes the bounds again even with the same mesh.
    world.setMesh(*instance, options.mesh);
    if (world.getMaterials(*instance) != options.materials) {
        world.setMaterials(*instance, std::move(options.materials));
    }

    world.setTransform(*instance, options.transform);
    world.setTint(*instance, options.tint);
    world.setCustomData(*instance, options.customData);
    world.setLayers(*instance, options.layers);
    world.setCastsShadows(*instance, options.castsShadows);
    world.setVisible(*instance, options.visible);
    world.setCulled(*instance, options.culled);
}

void BillboardInstance3D::remove(RenderWorld3D& world) noexcept {
    if (instance) {
        world.remove(*std::exchange(instance, std::nullopt));
    }
}

bool BillboardInstance3D::isReached(const Billboard3D& billboard, const RenderWorld3D::RaycastOptions& options) const noexcept {
    return instance && billboard.pickable && (billboard.layers & options.layers) != 0 && (billboard.visible || options.hidden);
}

std::optional<RenderWorld3D::Hit> BillboardInstance3D::raycast(const RenderWorld3D& world, const Billboard3D& billboard, const math::Rect2D& area, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    if (!isReached(billboard, options) || area.isEmpty()) {
        return std::nullopt;
    }

    const std::optional<math::Mat4> placed = place(billboard, world.getTransform(*instance), ray, options);
    if (!placed) {
        return std::nullopt;
    }

    // The two triangles of the rectangle, from its bottom left and from its top right corner, share the diagonal.
    const math::Vec3 low = placed->apply({area.x, area.y, 0.0F});
    const math::Vec3 lowRight = placed->apply({area.getRight(), area.y, 0.0F});
    const math::Vec3 highLeft = placed->apply({area.x, area.getBottom(), 0.0F});
    const math::Vec3 high = placed->apply({area.getRight(), area.getBottom(), 0.0F});
    const math::Triangle3D lower{low, lowRight, highLeft};
    const math::Triangle3D upper{high, highLeft, lowRight};
    std::optional<math::RayHit3D> met = math::Geometry3D::raycast(ray, lower);
    const bool below = met.has_value();
    met = below ? met : math::Geometry3D::raycast(ray, upper);
    if (!met) {
        return std::nullopt;
    }

    const math::Vec3 weights = (below ? lower : upper).getBarycentric(met->point);
    const math::Vec2 share = below ? math::Vec2{weights.y, 1.0F - weights.z} : math::Vec2{1.0F - weights.y, weights.z};
    const math::Vec3 facing = math::Vec3::cross(lowRight - low, highLeft - low).getNormalized();
    return RenderWorld3D::Hit{.instance = *instance, .point = met->point, .normal = met->normal, .smoothNormal = facing, .uv = share, .front = math::Vec3::dot(facing, ray.direction) < 0.0F, .distance = met->distance};
}

std::optional<RenderWorld3D::Hit> BillboardInstance3D::raycast(const RenderWorld3D& world, const Billboard3D& billboard, const MeshData3D& data, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    if (!isReached(billboard, options)) {
        return std::nullopt;
    }

    const math::Mat4& model = world.getTransform(*instance);
    std::optional<RenderWorld3D::Hit> nearest;
    for (std::size_t corner = 0; corner + 2 < data.indices.size(); corner += 3) {
        const math::Triangle3D triangle{model.apply(data.positions[data.indices[corner]]), model.apply(data.positions[data.indices[corner + 1]]), model.apply(data.positions[data.indices[corner + 2]])};
        const std::optional<math::RayHit3D> met = math::Geometry3D::raycast(ray, triangle);
        if (!met || (nearest && met->distance >= nearest->distance)) {
            continue;
        }

        const math::Vec3 facing = math::Vec3::cross(triangle.b - triangle.a, triangle.c - triangle.a).getNormalized();
        nearest = RenderWorld3D::Hit{.instance = *instance, .triangle = static_cast<std::uint32_t>(corner / 3), .point = met->point, .normal = met->normal, .smoothNormal = facing, .front = math::Vec3::dot(facing, ray.direction) < 0.0F, .distance = met->distance};
    }

    return nearest;
}

std::optional<MeshInstance3D> BillboardInstance3D::findInside(const RenderWorld3D& world, const Billboard3D& billboard, const math::Rect2D& area, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    if (!isReached(billboard, options.reach) || area.isEmpty() || (billboard.isTurning() && options.reach.camera == nullptr)) {
        return std::nullopt;
    }

    const std::optional<math::Mat4> placed = place(billboard, world.getTransform(*instance), {}, options.reach);
    if (!placed) {
        return std::nullopt;
    }

    const std::array<math::Triangle3D, 2> halves{{
        {{area.x, area.y, 0.0F}, {area.getRight(), area.y, 0.0F}, {area.x, area.getBottom(), 0.0F}},
        {{area.getRight(), area.getBottom(), 0.0F}, {area.x, area.getBottom(), 0.0F}, {area.getRight(), area.y, 0.0F}},
    }};
    const bool reached = FrustumCut3D(frustum, *placed).reaches(halves.size(), [&halves](std::size_t half) { return halves[half]; }, options.whole);
    return reached != options.inverted ? instance : std::nullopt;
}

std::optional<MeshInstance3D> BillboardInstance3D::findInside(const RenderWorld3D& world, const Billboard3D& billboard, const MeshData3D& data, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    if (!isReached(billboard, options.reach) || data.indices.empty()) {
        return std::nullopt;
    }

    // clang-format off
    const auto getTriangle = [&data](std::size_t triangle) {
        const std::size_t corner = triangle * 3;
        return math::Triangle3D{data.positions[data.indices[corner]], data.positions[data.indices[corner + 1]], data.positions[data.indices[corner + 2]]};
    };
    // clang-format on
    const bool reached = FrustumCut3D(frustum, world.getTransform(*instance)).reaches(data.indices.size() / 3, getTriangle, options.whole);
    return reached != options.inverted ? instance : std::nullopt;
}

// Without a camera, the viewer stands at the origin of the ray and holds the head level.
BillboardInstance3D::Viewer BillboardInstance3D::findViewer(math::Vec3 center, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) {
    if (options.camera != nullptr) {
        return {.position = options.camera->position, .right = options.camera->getRight(), .up = options.camera->getUp()};
    }

    const math::Vec3 back = ray.origin - center;
    const math::Vec3 across = math::Vec3::cross(math::Vec3::up(), back);
    const math::Vec3 right = across.getLengthSquared() > kLeastAcross ? across.getNormalized() : math::Vec3::right();
    const math::Vec3 up = math::Vec3::cross(back, right);
    return {.position = ray.origin, .right = right, .up = up.getLengthSquared() > 0.0F ? up.getNormalized() : math::Vec3::up()};
}

std::optional<math::Mat4> BillboardInstance3D::place(const Billboard3D& billboard, const math::Mat4& model, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) {
    if (!billboard.isTurning()) {
        return model;
    }

    if (billboard.screenSize && (options.camera == nullptr || !(options.viewSize.x > 0.0F) || !(options.viewSize.y > 0.0F))) {
        return std::nullopt;
    }

    const math::Vec3 center = model.getTranslation();
    const math::Vec3 columnX = model.getColumn(0).getXyz();
    const math::Vec3 columnY = model.getColumn(1).getXyz();
    math::Vec2 size{columnX.getLength(), columnY.getLength()};
    size.x = model.getLinear().getDeterminant() < 0.0F ? -size.x : size.x;
    math::Vec3 right = size.x != 0.0F ? columnX / size.x : math::Vec3::right();
    math::Vec3 up = size.y > 0.0F ? columnY / size.y : math::Vec3::up();
    const Viewer viewer = findViewer(center, ray, options);
    if (billboard.mode == Billboard3D::Mode::Cylindrical) {
        const math::Vec3 across = math::Vec3::cross(up, viewer.position - center);
        right = across.getLengthSquared() > kLeastAcross ? across.getNormalized() : right;
    } else if (billboard.mode == Billboard3D::Mode::Spherical) {
        const math::Vec2 lean = getLean(right, up);
        right = viewer.right * lean.x + viewer.up * lean.y;
        up = viewer.up * lean.x - viewer.right * lean.y;
    }

    size = size * (billboard.screenSize ? getPointMeters(center, options) : 1.0F);
    const math::Vec3 normal = math::Vec3::cross(right, up);
    return math::Mat4::fromLinear(math::Mat3::fromColumns(right * size.x, up * size.y, normal), center);
}

// The scale of the projection along the up axis of the camera gives the height of the view at the depth of the point.
float BillboardInstance3D::getPointMeters(math::Vec3 point, const RenderWorld3D::RaycastOptions& options) {
    const Camera3D& camera = *options.camera;
    const math::Mat4 viewProjection = camera.getProjectionMatrix(options.viewSize, math::Mat4::DepthRange::ZeroToOne, false) * camera.getViewMatrix();
    const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
    const math::Vec4 above = viewProjection * math::Vec4::fromVec3(camera.getUp(), 0.0F);
    return 2.0F * std::abs(clip.w) / std::max(options.viewSize.y * math::Vec2{above.x, above.y}.getLength(), kLeastHeight);
}

math::Vec2 BillboardInstance3D::getLean(math::Vec3 right, math::Vec3 up) noexcept {
    const math::Vec3 normal = math::Vec3::cross(right, up);
    const math::Vec3 level{normal.z, 0.0F, -normal.x};
    const float size = level.getLength();
    return size > kLeastLevel ? math::Vec2{math::Vec3::dot(right, level) / size, -math::Vec3::dot(up, level) / size} : math::Vec2{1.0F, 0.0F};
}

} // namespace haylen::graphics3d
