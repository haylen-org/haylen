#include "haylen/3d/graphics/DebugShapes3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "3d/graphics/NormalTurn3D.hpp"
#include "haylen/3d/animation/PoseSampler3D.hpp"
#include "haylen/3d/animation/Track3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Transform3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

void DebugShapes3D::drawLight(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style) {
    switch (light.type) {
    case lighting3d::Light3D::Type::Directional:
        drawSun(target, light, color, style);
        break;
    case lighting3d::Light3D::Type::Point:
        target.drawSphere(light.position, kLightMark, color, style);
        target.drawSphere(light.position, light.range, color, style);
        break;
    case lighting3d::Light3D::Type::Spot:
        drawSpot(target, light, color, style);
        break;
    case lighting3d::Light3D::Type::Rectangle:
        drawRectangle(target, light, color, style);
        break;
    case lighting3d::Light3D::Type::Disk:
        drawDisk(target, light, color, style);
        break;
    case lighting3d::Light3D::Type::Ambient:
        target.drawSphere(light.position, kLightMark, color, style);
        break;
    case lighting3d::Light3D::Type::Hemisphere:
        target.drawSphere(light.position, kLightMark, color, style);
        target.drawArrow(light.position, light.position + light.direction * kLightArrow, color, style);
        break;
    }
}

// The rays of a sun are parallel, so one arrow leaves the middle of the disk and one each quarter of its edge.
void DebugShapes3D::drawSun(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style) {
    const auto [side, other] = DebugDraw3D::getAcross(light.direction);
    const math::Vec3 ray = light.direction * kLightArrow;
    target.drawCircle(light.position, light.direction, kLightMark, color, style);
    for (const math::Vec3 offset : {math::Vec3{}, side, -side, other, -other}) {
        const math::Vec3 from = light.position + offset * kLightMark;
        target.drawArrow(from, from + ray, color, style);
    }
}

void DebugShapes3D::drawSpot(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style) {
    target.drawCone(light.position, light.direction, light.outerConeAngle, light.range, color, style);
    if (light.innerConeAngle > 0.0F) {
        target.drawCircle(light.position + light.direction * (light.range * std::cos(light.innerConeAngle)), light.direction, light.range * std::sin(light.innerConeAngle), color, style);
    }
}

void DebugShapes3D::drawRectangle(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style) {
    const math::Vec3 wide = light.widthAxis * (light.size.x * 0.5F);
    const math::Vec3 tall = math::Vec3::cross(light.widthAxis, light.direction) * (light.size.y * 0.5F);
    const std::array<math::Vec3, 4> corners{light.position - wide - tall, light.position + wide - tall, light.position + wide + tall, light.position - wide + tall};
    target.drawPolyline(corners, true, color, style);
    target.drawArrow(light.position, light.position + light.direction * kLightArrow, color, style);
}

void DebugShapes3D::drawDisk(DebugDraw3D& target, const lighting3d::Light3D& light, math::Color color, const DebugDraw3D::Style& style) {
    constexpr std::size_t kSides = 32;
    const math::Vec3 wide = light.widthAxis * (light.size.x * 0.5F);
    const math::Vec3 tall = math::Vec3::cross(light.widthAxis, light.direction) * (light.size.y * 0.5F);
    std::array<math::Vec3, kSides> edge{};
    for (std::size_t side = 0; side < kSides; ++side) {
        const float angle = static_cast<float>(side) * 2.0F * math::Math::kPi / static_cast<float>(kSides);
        edge[side] = light.position + wide * std::cos(angle) + tall * std::sin(angle);
    }

    target.drawPolyline(edge, true, color, style);
    target.drawArrow(light.position, light.position + light.direction * kLightArrow, color, style);
}

// The space is the cube of clip space through the inverse of the projection, whose oblique plane and jitter belong to the images of the camera and not to the space it sees.
void DebugShapes3D::drawCamera(DebugDraw3D& target, const Camera3D& camera, const CameraReach& reach, math::Color color, const DebugDraw3D::Style& style) {
    if (!(reach.distance > camera.nearPlane) || !(reach.aspect > 0.0F)) {
        return;
    }

    Camera3D shown = camera;
    shown.farPlane = std::min(camera.farPlane, reach.distance);
    shown.obliquePlane.reset();
    shown.jitter = {};
    const math::Mat4 projection = shown.getProjectionMatrix({reach.aspect, 1.0F}, math::Mat4::DepthRange::ZeroToOne, false);
    target.drawBox({{-1.0F, -1.0F, 0.0F}, {1.0F, 1.0F, 1.0F}}, shown.getWorldMatrix() * projection.getInverse(), color, style);
}

void DebugShapes3D::drawBounds(DebugDraw3D& target, const RenderWorld3D& world, MeshInstance3D instance, math::Color color, const DebugDraw3D::Style& style) {
    const Mesh3D& mesh = world.getMesh(instance);
    if (world.isBatched(instance) || world.getSplats(instance) || mesh.isSkinned() || mesh.hasMorphTargets()) {
        const math::Sphere3D& bounds = world.getBounds(instance);
        target.drawSphere(bounds.center, bounds.radius, color, style);
        return;
    }

    target.drawBox(mesh.getBox(), world.getTransform(instance), color, style);
}

void DebugShapes3D::drawSkeleton(DebugDraw3D& target, const animation3d::Pose3D& pose, const math::Mat4& transform, math::Color color, const DebugDraw3D::Style& style) {
    const std::span<const animation3d::Skeleton3D::Bone> bones = pose.getSkeleton().getBones();
    const std::span<const math::Mat4> matrices = pose.getModelMatrices();
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        const math::Mat4 placement = transform * matrices[bone];
        if (!bones[bone].parent) {
            target.drawAxes(placement, kRootAxes, style);
            continue;
        }

        const math::Vec3 joint = placement.getTranslation();
        const math::Vec3 parent = transform.apply(matrices[*bones[bone].parent].getTranslation());
        target.drawLine(parent, joint, color, style);
        target.drawAxes(placement, math::Vec3::distance(parent, joint) * kBoneAxes, style);
    }
}

void DebugShapes3D::drawBoneNames(DebugDraw3D& target, const animation3d::Pose3D& pose, const math::Mat4& transform, math::Color color, const DebugDraw3D::LabelStyle& style) {
    const std::span<const animation3d::Skeleton3D::Bone> bones = pose.getSkeleton().getBones();
    const std::span<const math::Mat4> matrices = pose.getModelMatrices();
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        target.drawText(transform.apply(matrices[bone].getTranslation()), bones[bone].name, color, style);
    }
}

// The path of a bone samples every bone, since the bones above it carry it, while a track of a node gives its position alone.
void DebugShapes3D::drawPath(DebugDraw3D& target, const std::shared_ptr<const animation3d::Clip3D>& clip, std::string_view name, const PathOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    if (options.points < 2) {
        throw std::invalid_argument("The path of an animation needs two points or more.");
    }

    std::vector<math::Vec3> path(static_cast<std::size_t>(options.points));
    const float step = clip->getDuration() / static_cast<float>(options.points - 1);
    if (!options.skeleton) {
        const std::optional<std::size_t> found = clip->findTrack(name, "position");
        if (!found || clip->getTracks()[*found].getType() != animation3d::Track3D::Type::Vec3) {
            throw std::invalid_argument(std::format("The clip \"{}\" moves no node named \"{}\". Name the target of a track of the property \"position\", or give the skeleton whose bone the clip moves.", clip->getName(), name));
        }

        const animation3d::Track3D& track = clip->getTracks()[*found];
        std::array<float, 3> position{};
        std::size_t cursor = 0;
        for (std::size_t index = 0; index < path.size(); ++index) {
            track.sample(step * static_cast<float>(index), position, cursor);
            path[index] = options.transform.apply({position[0], position[1], position[2]});
        }

        target.drawPolyline(path, false, color, style);
        return;
    }

    const std::optional<std::size_t> bone = options.skeleton->findBone(name);
    if (!bone) {
        throw std::invalid_argument(std::format("The skeleton of the path of the clip \"{}\" has no bone named \"{}\".", clip->getName(), name));
    }

    const animation3d::PoseSampler3D sampler(clip, options.skeleton);
    animation3d::Pose3D pose(options.skeleton);
    std::vector<std::size_t> cursors(sampler.getBoundTrackCount());
    for (std::size_t index = 0; index < path.size(); ++index) {
        sampler.sample(step * static_cast<float>(index), pose.getLocalTransforms(), cursors);
        pose.computeModelMatrices();
        path[index] = options.transform.apply(pose.getModelMatrices()[*bone].getTranslation());
    }

    target.drawPolyline(path, false, color, style);
}

std::shared_ptr<const Mesh3D::KeptData> DebugShapes3D::getData(const Mesh3D& mesh, std::string_view lines) {
    std::shared_ptr<const Mesh3D::KeptData> data = mesh.isValid() ? mesh.getKeptData() : nullptr;
    if (!data) {
        throw std::invalid_argument(std::format("The {} of a mesh draw from the data that it was made with. Make the mesh with the option \"keepData\".", lines));
    }

    return data;
}

void DebugShapes3D::drawDirection(DebugDraw3D& target, math::Vec3 from, math::Vec3 direction, float length, math::Color color, const DebugDraw3D::Style& style) {
    if (const float size = direction.getLength(); size > 0.0F) {
        target.drawLine(from, from + direction * (length / size), color, style);
    }
}

void DebugShapes3D::drawNormals(DebugDraw3D& target, const Mesh3D& mesh, const math::Mat4& transform, float length, math::Color color, const DebugDraw3D::Style& style) {
    const std::shared_ptr<const Mesh3D::KeptData> kept = getData(mesh, "normals");
    const MeshData3D& data = kept->data;
    if (data.normals.empty()) {
        throw std::invalid_argument("The mesh has no normals to draw. Give its data normals, such as with \"generateNormals\".");
    }

    const math::Mat3 normalMatrix = NormalTurn3D::of(transform);
    for (std::size_t vertex = 0; vertex < data.positions.size(); ++vertex) {
        const math::Vec3 from = transform.apply(data.positions[vertex]);
        const math::Vec3 normal = normalMatrix * data.normals[vertex];
        drawDirection(target, from, normal, length, color, style);
    }
}

void DebugShapes3D::drawTangents(DebugDraw3D& target, const Mesh3D& mesh, const math::Mat4& transform, float length, math::Color color, const DebugDraw3D::Style& style) {
    const std::shared_ptr<const Mesh3D::KeptData> kept = getData(mesh, "tangents");
    const MeshData3D& data = kept->data;
    if (data.tangents.empty()) {
        throw std::invalid_argument("The mesh has no tangents to draw. Give its data tangents, such as with \"generateTangents\".");
    }

    for (std::size_t vertex = 0; vertex < data.positions.size(); ++vertex) {
        const math::Vec3 from = transform.apply(data.positions[vertex]);
        const math::Vec3 tangent = transform.applyVector(data.tangents[vertex].getXyz());
        drawDirection(target, from, tangent, length, color, style);
    }
}

template <typename Tree> void DebugShapes3D::drawNodes(DebugDraw3D& target, const Tree& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    // clang-format off
    tree.forEachNode([&](const math::Box3D& box, int depth) {
        if (depth > options.maxDepth) {
            return false;
        }

        const float opacity = std::max(1.0F - kLevelFade * static_cast<float>(depth), kLeastOpacity);
        target.drawBox(box, options.transform, {color.r, color.g, color.b, color.a * opacity}, style);
        return true;
    });
    // clang-format on
}

void DebugShapes3D::drawTree(DebugDraw3D& target, const spatial3d::Octree3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    drawNodes(target, tree, options, color, style);
}

void DebugShapes3D::drawTree(DebugDraw3D& target, const spatial3d::Bvh3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    drawNodes(target, tree, options, color, style);
}

void DebugShapes3D::drawTree(DebugDraw3D& target, const spatial3d::MeshBvh3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    drawNodes(target, tree, options, color, style);
}

void DebugShapes3D::drawTree(DebugDraw3D& target, const spatial3d::AabbTree3D& tree, const TreeOptions& options, math::Color color, const DebugDraw3D::Style& style) {
    drawNodes(target, tree, options, color, style);
}

} // namespace haylen::graphics3d
