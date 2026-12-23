#include "3d/graphics/PointCloudBody3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <utility>

#include "3d/graphics/FrustumCut3D.hpp"
#include "3d/graphics/PointCloudKit3D.hpp"
#include "3d/graphics/PointPacker3D.hpp"
#include "3d/graphics/PointScale3D.hpp"
#include "3d/graphics/StrokeRank3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Triangle3D.hpp"

namespace haylen::graphics3d {

void PointCloudBody3D::setNodes(std::shared_ptr<PointNodes3D> value) {
    std::ranges::transform(placed, std::back_inserter(replaced), &Placed::instance);
    placed.clear();
    nodes = std::move(value);
    shown.clear();
    table.reset();
    materials.clear();
    nodesChanged = true;
}

void PointCloudBody3D::setDetail(float spacing, bool shadows) noexcept {
    pixelSpacing = spacing;
    castsShadows = shadows;
}

void PointCloudBody3D::beginNodes() noexcept {
    next.clear();
}

void PointCloudBody3D::endNodes() {
    std::ranges::sort(next, {}, &Drawn::node);
    if (next != shown) {
        std::swap(next, shown);
        nodesChanged = true;
    }
}

void PointCloudBody3D::dropDeparted(const PointCloudKit3D& kit) {
    const std::uint64_t latest = kit.getPool().getDepartures();
    if (latest == departures) {
        return;
    }

    departures = latest;
    const auto left = std::ranges::remove_if(shown, [this](const Drawn& drawn) { return nodes->getBlock(drawn.node) != drawn.block; });
    nodesChanged = nodesChanged || !left.empty();
    shown.erase(left.begin(), left.end());
}

void PointCloudBody3D::makeMaterials(const PointCloudKit3D& kit, const PointCloud3D::Options& options) {
    Material3D::Options look = options.draw.makeMaterial(kit.getShaders().get("pointcloud3d"), false);
    look.model = options.draw.lit && options.data->hasNormals() ? Material3D::Model::Lit : Material3D::Model::Unlit;
    look.alphaMode = options.shape == Points3D::Shape::Circle ? Material3D::AlphaMode::Mask : Material3D::AlphaMode::Opaque;
    look.alphaCutoff = kLeastAlpha;
    for (std::size_t index = materials.size(); index < kit.getPool().getTextureCount(); ++index) {
        Material3D material = Material3D::create(look);
        material.set("point_cloud_shape", math::Color{options.draw.screenSize ? options.size.value_or(0.0F) : 0.0F, kPointShare, 0.0F, 0.0F});
        material.setTexture("point_cloud_points", kit.getPool().getTexture(index));
        material.setTexture("point_cloud_nodes", table->getTexture());
        materials.push_back(std::move(material));
    }
}

void PointCloudBody3D::show(RenderWorld3D& world, PointCloudKit3D& kit, const PointCloud3D::Options& options, bool lookChanged) {
    if (!nodes) {
        leave(world);
        return;
    }

    dropDeparted(kit);
    if (lookChanged) {
        materials.clear();
        leave(world);
    }

    if (!table) {
        table = std::make_shared<PointImage3D>(kit.getDevice(), PointNodes3D::kTableWidth, nodes->getTableRows());
        kit.getDevice().follow(table);
    }

    // The materials follow the textures of the pool, which come and leave with what the views need.
    if (const std::size_t textures = kit.getPool().getTextureCount(); materials.size() != textures) {
        materials.resize(std::min(materials.size(), textures));
        makeMaterials(kit, options);
    }

    if (nodesChanged) {
        place(world, kit, options);
        table->send(kit.getDevice());
        nodesChanged = false;
    } else if (transform != options.transform) {
        for (const Placed& one : placed) {
            world.setTransform(one.instance, getCube(getNode(one.drawn), options.transform));
        }
    }

    if (color != options.color) {
        for (const Placed& one : placed) {
            world.setTint(one.instance, options.color);
        }
    }

    transform = options.transform;
    color = options.color;
}

// Both lists run in the order of the octree, so one pass keeps the nodes that stay, adds those that came and removes those that left.
void PointCloudBody3D::place(RenderWorld3D& world, PointCloudKit3D& kit, const PointCloud3D::Options& options) {
    kept.clear();
    auto before = placed.cbegin();
    for (const Drawn& drawn : shown) {
        while (before != placed.cend() && before->drawn.node < drawn.node) {
            world.remove((before++)->instance);
        }

        const bool stays = before != placed.cend() && before->drawn.node == drawn.node;
        if (stays && before->drawn.block == drawn.block) {
            if (before->drawn.children != drawn.children) {
                writeTable(drawn);
            }

            world.setTransform(before->instance, getCube(getNode(drawn), options.transform));
            kept.push_back({.drawn = drawn, .instance = (before++)->instance});
            continue;
        }

        if (stays) {
            world.remove((before++)->instance);
        }

        writeTable(drawn);
        kept.push_back({.drawn = drawn, .instance = add(world, kit, options, drawn)});
    }

    for (; before != placed.cend(); ++before) {
        world.remove(before->instance);
    }

    std::swap(placed, kept);
}

// Points of the screen cover more of the world the farther they lie, and those of a size in meters may be wider than their cube, so no sphere of the world holds either.
MeshInstance3D PointCloudBody3D::add(RenderWorld3D& world, PointCloudKit3D& kit, const PointCloud3D::Options& options, const Drawn& drawn) const {
    const PointOctree3D::Node& node = getNode(drawn);
    return world.add({
        .mesh = kit.getMesh(node.count),
        .materials = {materials[PointPool3D::getTextureIndex(drawn.block)]},
        .transform = getCube(node, options.transform),
        .tint = options.color,
        .customData = getCustomData(drawn, options),
        .layers = options.draw.layers,
        .castsShadows = options.draw.castsShadows,
        .receivesShadows = options.draw.receivesShadows,
        .visible = options.draw.visible,
        .culled = !options.size.has_value(),
    });
}

void PointCloudBody3D::writeTable(const Drawn& drawn) {
    const PointOctree3D::Node& node = getNode(drawn);
    const std::uint32_t rank = nodes->getRank(drawn.node);
    const std::uint32_t halvings = static_cast<std::uint32_t>(node.level) - node.depth;
    const PointImage3D::Texel texel{drawn.children, static_cast<std::uint8_t>(halvings | rank >> 16U << 5U), static_cast<std::uint8_t>(rank & 0xFFU), static_cast<std::uint8_t>(rank >> 8U & 0xFFU)};
    const auto place = static_cast<int>(nodes->getTablePlace(drawn.node));
    table->put(place % PointNodes3D::kTableWidth, place / PointNodes3D::kTableWidth, texel);
}

const PointOctree3D::Node& PointCloudBody3D::getNode(const Drawn& drawn) const noexcept {
    return nodes->getOctree().getNodes()[drawn.node];
}

math::Mat4 PointCloudBody3D::getCube(const PointOctree3D::Node& node, const math::Mat4& transform) noexcept {
    return transform * math::Mat4::compose(node.corner, math::Quat::identity(), {node.size, node.size, node.size});
}

math::Vec4 PointCloudBody3D::getCustomData(const Drawn& drawn, const PointCloud3D::Options& options) const noexcept {
    const PointOctree3D::Node& node = getNode(drawn);
    const float share = options.size && !options.draw.screenSize ? *options.size / node.size : 0.0F;
    return {static_cast<float>(drawn.block % PointPool3D::kTextureBlocks), static_cast<float>(nodes->getTablePlace(drawn.node)), static_cast<float>(node.count), share};
}

float PointCloudBody3D::getScale(const math::Mat4& transform) noexcept {
    return (transform.getColumn(0).getXyz().getLength() + transform.getColumn(1).getXyz().getLength() + transform.getColumn(2).getXyz().getLength()) / 3.0F;
}

void PointCloudBody3D::leave(RenderWorld3D& world) noexcept {
    for (const Placed& one : placed) {
        world.remove(one.instance);
    }

    for (const MeshInstance3D instance : replaced) {
        world.remove(instance);
    }

    placed.clear();
    replaced.clear();
    nodesChanged = true;
}

bool PointCloudBody3D::holds(MeshInstance3D instance) const noexcept {
    return std::ranges::find(placed, instance, &Placed::instance) != placed.end() || std::ranges::find(replaced, instance) != replaced.end();
}

float PointCloudBody3D::getGap(Drawn drawn, math::Vec3 place) const noexcept {
    while (true) {
        const std::array<unsigned, 3> side{place.x >= 0.5F ? 1U : 0U, place.y >= 0.5F ? 1U : 0U, place.z >= 0.5F ? 1U : 0U};
        const unsigned octant = side[0] | side[1] << 1U | side[2] << 2U;
        const std::uint32_t child = (drawn.children >> octant & 1U) != 0 ? nodes->getChild(drawn.node, octant) : drawn.node;
        const auto found = std::ranges::lower_bound(placed, child, {}, [](const Placed& one) { return one.drawn.node; });
        if (child == drawn.node || found == placed.end() || found->drawn.node != child) {
            return nodes->getOctree().getSpacing(getNode(drawn));
        }

        drawn = found->drawn;
        place = place * 2.0F - math::Vec3{static_cast<float>(side[0]), static_cast<float>(side[1]), static_cast<float>(side[2])};
    }
}

std::optional<RenderWorld3D::Hit> PointCloudBody3D::raycast(const RenderWorld3D& world, const PointCloudKit3D& kit, const PointCloud3D::Options& cloud, const math::Ray3D& ray, const RenderWorld3D::RaycastOptions& options) const {
    const DrawOptions3D& draw = cloud.draw;
    if (!draw.pickable || !kit.isRunning() || (draw.layers & options.layers) == 0 || (!draw.visible && !options.hidden)) {
        return std::nullopt;
    }

    const PointScale3D screen(options);
    const float scale = getScale(transform);
    std::optional<RenderWorld3D::Hit> nearest;
    StrokeRank3D rank;
    for (const Placed& one : getStanding()) {
        const PointOctree3D::Node& node = getNode(one.drawn);
        const math::Mat4 cube = getCube(node, transform);
        const float widest = cloud.size ? *cloud.size * scale : nodes->getOctree().getSpacing(node) * kPointShare * scale;

        // Half the width of a point that draws no wider than `width`, and that width with the thresholds, at a point of the world.
        // clang-format off
        const auto getDrawn = [&](math::Vec3 point, float width) {
            return 0.5F * (cloud.size && draw.screenSize ? *cloud.size * screen.getMeters(point) : width);
        };
        const auto getAllowed = [&](math::Vec3 point, float width) {
            return getDrawn(point, width) + options.threshold + options.screenThreshold * screen.getMeters(point);
        };
        // clang-format on

        // The farthest corner of the cube bounds what a point of the screen covers there.
        const math::Vec3 center = cube.apply(math::Vec3{0.5F, 0.5F, 0.5F});
        const float radius = (cube.getColumn(0).getXyz().getLength() + cube.getColumn(1).getXyz().getLength() + cube.getColumn(2).getXyz().getLength()) * 0.5F;
        const float along = std::clamp(math::Vec3::dot(center - ray.origin, ray.direction), 0.0F, ray.length);
        if ((center - ray.at(along)).getLength() > radius + getAllowed(center + ray.direction * (radius * 2.0F), widest)) {
            continue;
        }

        const ClipPlanes3D clip = world.getClipPlanes(one.instance, 0, options.camera);
        for (std::uint32_t index = 0; index < node.count; ++index) {
            const PointPacker3D::Packed packed = kit.getPool().readPoint(one.drawn.block, index);
            const math::Vec3 place = PointPacker3D::getPlace(packed);
            const math::Vec3 point = cube.apply(place);
            const float distance = math::Vec3::dot(point - ray.origin, ray.direction);
            const float miss = (point - ray.at(distance)).getLength();
            if (distance < 0.0F || distance > ray.length || miss > getAllowed(point, widest) || PointPacker3D::getAlpha(packed) * cloud.color.a < kLeastAlpha) {
                continue;
            }

            const float width = cloud.size ? widest : getGap(one.drawn, place) * kPointShare * scale;
            const float allowed = getAllowed(point, width);
            if (miss <= allowed && clip.keeps(point) && rank.take(distance, miss, getDrawn(point, width), allowed)) {
                nearest = RenderWorld3D::Hit{.instance = one.instance, .triangle = node.firstPoint + index, .point = point, .normal = -ray.direction, .smoothNormal = -ray.direction, .distance = distance};
            }
        }
    }

    return nearest;
}

std::optional<MeshInstance3D> PointCloudBody3D::findInside(const PointCloudKit3D& kit, const PointCloud3D::Options& cloud, const math::Frustum3D& frustum, const RenderWorld3D::FrustumOptions& options) const {
    const DrawOptions3D& draw = cloud.draw;
    auto standing = getStanding();
    if (standing.empty() || !draw.pickable || !kit.isRunning() || (draw.layers & options.reach.layers) == 0 || (!draw.visible && !options.reach.hidden)) {
        return std::nullopt;
    }

    // clang-format off
    const auto reaches = [&](const Placed& one) {
        const PointOctree3D::Node& node = getNode(one.drawn);
        const auto getTriangle = [&](std::size_t index) {
            const math::Vec3 place = PointPacker3D::getPlace(kit.getPool().readPoint(one.drawn.block, index));
            return math::Triangle3D{place, place, place};
        };
        return FrustumCut3D(frustum, getCube(node, transform)).reaches(node.count, getTriangle, options.whole);
    };
    // clang-format on
    const bool reached = options.whole ? std::ranges::all_of(standing, reaches) : std::ranges::any_of(standing, reaches);
    return reached != options.inverted ? std::optional(standing.front().instance) : std::nullopt;
}

} // namespace haylen::graphics3d
