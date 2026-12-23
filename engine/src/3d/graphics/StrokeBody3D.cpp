#include "3d/graphics/StrokeBody3D.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <utility>

#include "3d/graphics/FrustumCut3D.hpp"
#include "3d/graphics/StrokeKit3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/math/Triangle3D.hpp"

namespace haylen::graphics3d {

float StrokeBody3D::roundReach(const DrawOptions3D& draw, float reach) noexcept {
    return draw.screenSize || !(reach > 0.0F) ? 0.0F : std::exp2(std::ceil(std::log2(reach)));
}

void StrokeBody3D::build(StrokeKit3D& kit, const Shape& shape, const Writers& writers) {
    const math::Box3D bounds = shape.box.expanded(shape.reach);
    if (!shape.changing) {
        // clang-format off
        const auto make = [&kit, &shape, &writers, &bounds] {
            MeshData3D data;
            writers.vertices(shape.pieces, data);
            writers.indices(shape.pieces, data.indices);
            Mesh3D made = kit.createMesh(data, false);
            made.setBounds(bounds);
            return made;
        };
        // clang-format on
        mesh = kit.getMesh(shape.data, shape.reach, make);
        capacity = 0;
        return;
    }

    MeshData3D& data = kit.getScratch();
    if (shape.pieces > capacity) {
        capacity = shape.pieces + shape.pieces / kGrowthShare;
        writers.vertices(capacity, data);
        writers.indices(capacity, data.indices);
        mesh = kit.createMesh(data, true);
    } else {
        writers.vertices(shape.pieces, data);
        kit.updateMesh(mesh, data);
    }

    mesh.setDrawRange(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = static_cast<std::uint32_t>(shape.pieces * shape.indices)});
    mesh.setBounds(bounds);
}

// What keeps its size on the screen covers more of the world the farther it lies, so no sphere of the world holds it and it draws in every view of its layers.
void StrokeBody3D::show(RenderWorld3D& world, const DrawOptions3D& draw, std::span<const Material3D> materials, RenderWorld3D::InstanceOptions options) {
    options.mesh = mesh;
    options.layers = draw.layers;
    options.castsShadows = draw.castsShadows;
    options.receivesShadows = draw.receivesShadows;
    options.visible = draw.visible;
    options.culled = !draw.screenSize;
    instance.show(world, materials, std::move(options));
}

void StrokeBody3D::leave(RenderWorld3D& world) noexcept {
    instance.remove(world);
}

float StrokeBody3D::Measure::getDrawn(math::Vec3 point, float width) const noexcept {
    return width * 0.5F * (screenSize ? points.getMeters(point) : scale);
}

float StrokeBody3D::Measure::getAllowed(math::Vec3 point, float width) const noexcept {
    return getDrawn(point, width) + threshold + screenThreshold * points.getMeters(point);
}

// The ray misses each point of the piece by an offset that runs straight along the piece, and may miss it by a width that does too, so the point that it misses by the smallest share of that width has a closed form.
std::optional<StrokeBody3D::Pass> StrokeBody3D::meet(const math::Ray3D& ray, const Piece& piece, const Measure& measure) noexcept {
    const float fromAlong = math::Vec3::dot(piece.from - ray.origin, ray.direction);
    const float toAlong = math::Vec3::dot(piece.to - ray.origin, ray.direction);
    float first = 0.0F;
    float last = 1.0F;
    if (fromAlong < 0.0F || toAlong < 0.0F || fromAlong > ray.length || toAlong > ray.length) {
        const float run = toAlong - fromAlong;
        if (run == 0.0F) {
            return std::nullopt;
        }

        // The part of the piece beside the ray lies between its origin and its end.
        const float atOrigin = -fromAlong / run;
        const float atEnd = std::isfinite(ray.length) ? (ray.length - fromAlong) / run : (run > 0.0F ? 1.0F : 0.0F);
        first = std::max(std::min(atOrigin, atEnd), 0.0F);
        last = std::min(std::max(atOrigin, atEnd), 1.0F);
        if (first > last) {
            return std::nullopt;
        }
    }

    // The part itself has straight offsets and widths too, and lies in front of the camera, where the points of the screen have a size.
    const math::Vec3 way = piece.to - piece.from;
    const math::Vec3 from = piece.from + way * first;
    const math::Vec3 to = piece.from + way * last;
    const float widening = piece.toWidth - piece.fromWidth;
    const math::Vec3 fromMiss = from - ray.at(math::Vec3::dot(from - ray.origin, ray.direction));
    const math::Vec3 span = to - ray.at(math::Vec3::dot(to - ray.origin, ray.direction)) - fromMiss;
    const float fromAllowed = measure.getAllowed(from, piece.fromWidth + widening * first);
    const float toAllowed = measure.getAllowed(to, piece.fromWidth + widening * last);
    const math::Vec3 weighted = span * fromAllowed - fromMiss * (toAllowed - fromAllowed);
    const float slope = math::Vec3::dot(span, weighted);
    const float best = slope != 0.0F ? -math::Vec3::dot(fromMiss, weighted) / slope : 0.0F;
    const float along = std::clamp(std::isfinite(best) ? best : 0.0F, 0.0F, 1.0F);

    const float share = first + (last - first) * along;
    const math::Vec3 point = piece.from + way * share;
    const float width = piece.fromWidth + widening * share;
    const Pass pass{
        .distance = fromAlong + (toAlong - fromAlong) * share,
        .share = share,
        .miss = (fromMiss + span * along).getLength(),
        .drawn = measure.getDrawn(point, width),
        .allowed = measure.getAllowed(point, width),
    };
    return pass.miss <= pass.allowed ? std::optional(pass) : std::nullopt;
}

std::optional<RenderWorld3D::Hit> StrokeBody3D::raycast(const RenderWorld3D& world, const DrawOptions3D& draw, std::size_t count, core::FunctionRef<Piece(std::size_t)> get, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    if (!draw.pickable || !instance.isReached(draw.layers, draw.visible, options)) {
        return std::nullopt;
    }

    // Without a camera, a width in points of the screen has no size, so only the threshold in meters reaches the middle of the piece.
    const math::Mat4& model = world.getTransform(*instance.get());
    const float scale = (model.getColumn(0).getXyz().getLength() + model.getColumn(1).getXyz().getLength() + model.getColumn(2).getXyz().getLength()) / 3.0F;
    const ClipPlanes3D clip = world.getClipPlanes(*instance.get(), 0, options.camera);
    const Measure measure{.points = PointScale3D(options), .scale = scale, .screenSize = draw.screenSize, .threshold = options.threshold, .screenThreshold = options.screenThreshold};
    std::optional<RenderWorld3D::Hit> nearest;
    bool direct = false;
    float closest = std::numeric_limits<float>::infinity();
    for (std::size_t index = 0; index < count; ++index) {
        Piece piece = get(index);
        piece.from = model.apply(piece.from);
        piece.to = model.apply(piece.to);
        const std::optional<Pass> pass = meet(ray, piece, measure);
        if (!pass) {
            continue;
        }

        const math::Vec3 point = piece.from + (piece.to - piece.from) * pass->share;
        if (!clip.keeps(point)) {
            continue;
        }

        const bool under = pass->miss <= pass->drawn;
        const float rank = under ? pass->distance : pass->miss / pass->allowed;
        if (direct != under ? direct : rank >= closest) {
            continue;
        }

        direct = under;
        closest = rank;
        nearest = RenderWorld3D::Hit{.instance = *instance.get(), .triangle = piece.place, .point = point, .normal = -ray.direction, .smoothNormal = -ray.direction, .uv = {pass->share, 0.0F}, .distance = pass->distance};
    }

    return nearest;
}

std::optional<MeshInstance3D> StrokeBody3D::findInside(const RenderWorld3D& world, const DrawOptions3D& draw, std::size_t count, core::FunctionRef<Piece(std::size_t)> get, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    if (count == 0 || !draw.pickable || !instance.isReached(draw.layers, draw.visible, options.reach)) {
        return std::nullopt;
    }

    // clang-format off
    const auto getTriangle = [&get](std::size_t index) {
        const Piece piece = get(index);
        return math::Triangle3D{piece.from, piece.to, piece.to};
    };
    // clang-format on
    const bool reached = FrustumCut3D(frustum, world.getTransform(*instance.get())).reaches(count, getTriangle, options.whole);
    return reached != options.inverted ? instance.get() : std::nullopt;
}

} // namespace haylen::graphics3d
