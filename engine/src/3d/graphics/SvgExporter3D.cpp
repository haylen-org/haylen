#include "3d/graphics/SvgExporter3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/FaceSorter3D.hpp"
#include "3d/graphics/ModelMeshes3D.hpp"
#include "3d/graphics/ObliqueView3D.hpp"
#include "3d/graphics/SvgWriter3D.hpp"
#include "haylen/3d/animation/Skin3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshTools3D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

void SvgExporter3D::encode(core::JobSystem& jobs, const MeshComponent3D& meshes, const RenderWorld3D& world, const Camera3D& camera, const SvgExport3D& options, SvgExport3D::Callback done, core::Lifetime owner) {
    options.check();
    if (camera.stereo) {
        throw std::invalid_argument("An SVG image shows one view, so it takes a camera without stereo.");
    }

    const std::optional<Camera3D> background = ObliqueView3D::findBackgroundCamera(camera, {static_cast<float>(options.width), static_cast<float>(options.height)});
    const auto source = std::make_shared<const View>(readView(meshes, world, background ? *background : camera, options));
    // clang-format off
    jobs.run([source] {
        return SvgExporter3D(*source).draw();
    }, std::move(done), {.owner = std::move(owner)});
    // clang-format on
}

SvgExporter3D::View SvgExporter3D::readView(const MeshComponent3D& meshes, const RenderWorld3D& world, const Camera3D& camera, const SvgExport3D& options) {
    const math::Vec2 size{static_cast<float>(options.width), static_cast<float>(options.height)};
    View result{.options = options, .matrix = camera.getViewMatrix(), .projection = camera.getProjectionMatrix(size, math::Mat4::DepthRange::ZeroToOne, false), .parallel = camera.projection == Camera3D::Projection::Orthographic};
    result.planes.push_back({.normal = {0.0F, 0.0F, -1.0F}, .distance = camera.nearPlane});
    if (std::isfinite(camera.farPlane)) {
        result.planes.push_back({.normal = {0.0F, 0.0F, 1.0F}, .distance = -camera.farPlane});
    }

    if (camera.obliquePlane) {
        result.planes.push_back(placePlane(*camera.obliquePlane, camera));
    }

    const RenderWorld3D::Instances instances = world.getInstances();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        const float distance = math::Vec3::distance(instances.bounds[place].center, camera.position);
        const math::Vec2 reach = instances.drawDistances[place];
        if (instances.visible[place] == 0 || instances.shadowOnly[place] != 0 || (instances.layers[place] & camera.layers) == 0 || distance < reach.x || distance > reach.y || !world.getLodGroups().isDetailed(instances.slots[place])) {
            continue;
        }

        if (std::optional<Item> item = readItem(meshes, world, camera, place)) {
            result.items.push_back(std::move(*item));
        }
    }

    return result;
}

// A sprite, a text and every other surface that only a shader shapes has no triangles in memory and no color that an image without the shader shows, so the image leaves it out.
std::optional<SvgExporter3D::Item> SvgExporter3D::readItem(const MeshComponent3D& meshes, const RenderWorld3D& world, const Camera3D& camera, std::size_t place) {
    const RenderWorld3D::Instances instances = world.getInstances();
    const Mesh3D& mesh = instances.meshes[place];
    const std::vector<Material3D>& materials = instances.materials[place];
    if (instances.splats[place] || !mesh.isValid()) {
        return std::nullopt;
    }

    if (!mesh.hasKeptData()) {
        if (std::ranges::all_of(materials, &Material3D::hasShader)) {
            return std::nullopt;
        }

        const std::optional<nodes3d::Node3D> node = meshes.findNode(world, {.slot = instances.slots[place], .generation = instances.generations[instances.slots[place]]});
        throw std::invalid_argument(std::format("{} keeps no triangles in memory, which an SVG image of the view draws. Make the mesh with the option \"keepData\", load its model with it, or hide the mesh from the layers of the camera.", node ? std::format("The mesh of the node \"{}\"", node->getPath()) : std::string("A mesh of the world")));
    }

    Item item{.mesh = {.kept = mesh.getKeptData(), .drawRange = mesh.getDrawRange()}, .weights = instances.morphWeights[place], .palette = readPalette(instances.palettes[place])};
    for (const Material3D& material : materials) {
        item.paints.push_back(readPaint(ClipOwners3D::ofSurface(&camera, instances, place, material), material, camera, instances.tints[place]));
    }

    const RenderWorld3D::Batch& batch = instances.batches[place];
    if (!batch.batched) {
        item.transforms.push_back(instances.transforms[place]);
        item.tints.push_back(math::Color::white());
        return item;
    }

    for (std::size_t copy = 0; copy < batch.copies.transforms.size(); ++copy) {
        if (batch.copies.isVisible(copy)) {
            item.transforms.push_back(instances.transforms[place] * batch.copies.transforms[copy]);
            item.tints.push_back(batch.copies.tints.empty() ? math::Color::white() : batch.copies.tints[copy].getLinear());
        }
    }

    return item;
}

SvgExporter3D::Paint SvgExporter3D::readPaint(const ClipOwners3D& owners, const Material3D& material, const Camera3D& camera, const math::Color& tint) {
    const Material3D::Options& options = material.getOptions();
    const bool blended = options.alphaMode == Material3D::AlphaMode::Blend || options.alphaMode == Material3D::AlphaMode::Hashed;
    Paint paint{.base = options.baseColor.getLinear() * tint.getLinear(), .emissive = options.emissiveColor.getLinear() * options.emissiveStrength, .drawn = options.model != Material3D::Model::ShadowOnly && material.drawsSurface(), .blended = blended, .doubleSided = options.doubleSided, .shaded = options.model != Material3D::Model::Unlit};
    const ClipPlanes3D clip = owners.gather();
    paint.clipSetEnds = clip.getSetEnds();
    for (const math::Plane3D& plane : clip.getPlanes()) {
        paint.clipPlanes.push_back(placePlane(plane, camera));
    }

    return paint;
}

// A plane of the world in the space of the camera.
math::Plane3D SvgExporter3D::placePlane(const math::Plane3D& plane, const Camera3D& camera) noexcept {
    return {.normal = camera.getViewMatrix().getLinear() * plane.normal, .distance = -plane.getSignedDistance(camera.position)};
}

std::vector<math::Mat4> SvgExporter3D::readPalette(std::span<const float> rows) {
    std::vector<math::Mat4> palette;
    palette.reserve(rows.size() / animation3d::Skin3D::kRowFloats);
    for (std::size_t first = 0; first < rows.size(); first += animation3d::Skin3D::kRowFloats) {
        const std::span<const float> row = rows.subspan(first, animation3d::Skin3D::kRowFloats);
        palette.push_back(math::Mat4::fromColumns({row[0], row[4], row[8], 0.0F}, {row[1], row[5], row[9], 0.0F}, {row[2], row[6], row[10], 0.0F}, {row[3], row[7], row[11], 1.0F}));
    }

    return palette;
}

std::string SvgExporter3D::draw() {
    for (const Item& item : view.items) {
        const Mesh3D::KeptData& kept = *item.mesh.kept;
        const Surface& surface = getSurface(item.mesh);
        std::optional<MeshData3D> posed;
        if (!item.palette.empty() && kept.skinWeights) {
            posed = MeshTools3D::pose(kept.data, item.weights, *kept.skinWeights, item.palette);
        } else if (!item.palette.empty() || !item.weights.empty()) {
            posed = MeshTools3D::pose(kept.data, item.weights, item.palette);
        }

        for (std::size_t copy = 0; copy < item.transforms.size(); ++copy) {
            addCopy(item, copy, surface, posed ? *posed : kept.data);
        }
    }

    SvgWriter3D writer(view.options, view.projection);
    for (const ViewFace3D& face : FaceSorter3D(view.parallel).sort(std::move(faces))) {
        writer.add(face);
    }

    return writer.finish();
}

const SvgExporter3D::Surface& SvgExporter3D::getSurface(const ModelPlan3D::Mesh& mesh) {
    const Mesh3D::DrawRange range = mesh.drawRange.value_or(Mesh3D::DrawRange{.firstIndex = 0, .indexCount = std::numeric_limits<std::uint32_t>::max()});
    const SurfaceKey key{mesh.kept.get(), range.firstIndex, range.indexCount};
    if (const auto found = surfaces.find(key); found != surfaces.end()) {
        return found->second;
    }

    const MeshData3D& data = mesh.kept->data;
    std::vector<std::uint32_t> corners;
    std::vector<std::uint32_t> slots;
    for (const MeshData3D::Submesh& submesh : ModelMeshes3D::getSubmeshes(mesh)) {
        for (std::uint32_t corner = submesh.firstIndex; corner < submesh.firstIndex + submesh.indexCount; ++corner) {
            corners.push_back(data.getCorner(corner));
        }

        slots.resize(corners.size() / 3, submesh.material);
    }

    return surfaces.emplace(key, Surface{.topology = MeshTopology3D(data, corners), .slots = std::move(slots)}).first->second;
}

void SvgExporter3D::addCopy(const Item& item, std::size_t copy, const Surface& surface, const MeshData3D& data) {
    const math::Mat4 toView = view.matrix * item.transforms[copy];
    const float winding = toView.getLinear().getDeterminant() < 0.0F ? -1.0F : 1.0F;
    std::vector<math::Vec3> points;
    points.reserve(data.positions.size());
    for (const math::Vec3 position : data.positions) {
        points.push_back(toView.apply(position));
    }

    // The normal of the front of each triangle, zero for one without an area, and whether the camera sees that front.
    const MeshTopology3D& topology = surface.topology;
    std::vector<math::Vec3> normals;
    std::vector<bool> fronts;
    for (const std::array<std::uint32_t, 3>& triangle : topology.triangles) {
        const math::Vec3 from = points[triangle[0]];
        const math::Vec3 across = math::Vec3::cross(points[triangle[1]] - from, points[triangle[2]] - from) * winding;
        normals.push_back(across.isZero() || !across.isFinite() ? math::Vec3{} : across.getNormalized());
        fronts.push_back(view.parallel ? normals.back().z > 0.0F : math::Vec3::dot(normals.back(), from) < 0.0F);
    }

    const float threshold = std::cos(view.options.edgeAngle);
    for (std::size_t place = 0; place < topology.triangles.size(); ++place) {
        const std::array<std::uint32_t, 3>& triangle = topology.triangles[place];
        const Paint& paint = item.paints[std::min<std::size_t>(surface.slots[place], item.paints.size() - 1)];
        if (!paint.drawn || normals[place].isZero() || (!fronts[place] && !paint.doubleSided)) {
            continue;
        }

        std::array<bool, 3> edges{};
        for (std::size_t side = 0; side < 3; ++side) {
            const std::uint32_t from = topology.positionIds[triangle[side]];
            const std::uint32_t to = topology.positionIds[triangle[(side + 1) % 3]];
            if (from == to) {
                continue;
            }

            const MeshTopology3D::Edge& edge = topology.getEdge(from, to);
            const std::size_t other = edge.triangles[0] == place ? edge.triangles[1] : edge.triangles[0];
            edges[side] = edge.count != 2 || fronts[other] != fronts[place] || math::Vec3::dot(normals[other], normals[place]) < threshold;
        }

        // The corners run counter-clockwise as the camera sees them, whichever side of the triangle it sees.
        const math::Vec3 normal = fronts[place] ? normals[place] : -normals[place];
        ViewFace3D face{.corners = {}, .plane = {.normal = normal, .distance = math::Vec3::dot(normal, points[triangle[0]])}, .color = shade(item, paint, item.tints[copy], triangle, normal)};
        if (fronts[place] == (winding > 0.0F)) {
            face.corners = {{.point = points[triangle[0]], .edge = edges[0]}, {.point = points[triangle[1]], .edge = edges[1]}, {.point = points[triangle[2]], .edge = edges[2]}};
        } else {
            face.corners = {{.point = points[triangle[0]], .edge = edges[2]}, {.point = points[triangle[2]], .edge = edges[1]}, {.point = points[triangle[1]], .edge = edges[0]}};
        }

        addFace(std::move(face), paint);
    }
}

math::Color SvgExporter3D::shade(const Item& item, const Paint& paint, const math::Color& tint, const std::array<std::uint32_t, 3>& triangle, math::Vec3 normal) const {
    math::Color color = paint.base * tint;
    const std::vector<math::Color>& colors = item.mesh.kept->data.colors;
    if (!colors.empty()) {
        color = color * math::Color::lerp(math::Color::lerp(colors[triangle[0]], colors[triangle[1]], 0.5F), colors[triangle[2]], 1.0F / 3.0F);
    }

    const float light = paint.shaded ? 1.0F - view.options.shading * (1.0F - std::max(math::Vec3::dot(normal, kLight), 0.0F)) : 1.0F;
    const math::Color lit{color.r * light + paint.emissive.r, color.g * light + paint.emissive.g, color.b * light + paint.emissive.b, paint.blended ? color.a : 1.0F};
    return math::Color::fromLinear(lit);
}

void SvgExporter3D::addFace(ViewFace3D face, const Paint& paint) {
    for (const math::Plane3D& plane : view.planes) {
        const ViewFace3D::Side side = face.getSide(plane, 0.0F);
        if (side == ViewFace3D::Side::Back) {
            return;
        }

        if (side == ViewFace3D::Side::Across) {
            ViewFace3D front;
            ViewFace3D back;
            face.split(plane, 0.0F, front, back);
            face = std::move(front);
        }
    }

    cutFace(std::move(face), paint, 0);
}

// A set keeps what lies in front of any of its planes, so the part in front of a plane goes on to the next set and the part behind it to the next plane of the set.
void SvgExporter3D::cutFace(ViewFace3D face, const Paint& paint, std::size_t first) {
    if (first == paint.clipPlanes.size()) {
        keepFace(std::move(face));
        return;
    }

    std::size_t next = first;
    while (((paint.clipSetEnds >> next) & 1U) == 0) {
        ++next;
    }

    ++next;
    for (std::size_t index = first; index < next; ++index) {
        const math::Plane3D& plane = paint.clipPlanes[index];
        const ViewFace3D::Side side = face.getSide(plane, 0.0F);
        if (side == ViewFace3D::Side::Back) {
            continue;
        }

        if (side != ViewFace3D::Side::Across) {
            cutFace(std::move(face), paint, next);
            return;
        }

        ViewFace3D front;
        ViewFace3D back;
        face.split(plane, 0.0F, front, back);
        cutFace(std::move(front), paint, next);
        face = std::move(back);
    }
}

void SvgExporter3D::keepFace(ViewFace3D face) {
    constexpr float kFar = std::numeric_limits<float>::max();
    math::Vec2 lowest{kFar, kFar};
    math::Vec2 highest{-kFar, -kFar};
    for (const ViewFace3D::Corner& corner : face.corners) {
        const math::Vec2 place = SvgWriter3D::project(view.projection, view.options, corner.point);
        lowest = {std::min(lowest.x, place.x), std::min(lowest.y, place.y)};
        highest = {std::max(highest.x, place.x), std::max(highest.y, place.y)};
    }

    if (highest.x < 0.0F || highest.y < 0.0F || lowest.x > static_cast<float>(view.options.width) || lowest.y > static_cast<float>(view.options.height)) {
        return;
    }

    faces.push_back(std::move(face));
    SvgExport3D::checkFaces(faces.size());
}

} // namespace haylen::graphics3d
