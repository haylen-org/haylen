#include "haylen/3d/graphics/PointCloudData3D.hpp"

#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "3d/graphics/MemoryPointSource3D.hpp"
#include "3d/graphics/PointListCheck3D.hpp"
#include "3d/graphics/PointOctree3D.hpp"
#include "3d/graphics/PointPacker3D.hpp"

namespace haylen::graphics3d {

static_assert(PointCloudData3D::kMaxPoints == PointOctree3D::kMaxPoints);

PointCloudData3D::PointCloudData3D(std::unique_ptr<const PointCloudSource3D> pointSource) : source(std::move(pointSource)) {}

PointCloudData3D::~PointCloudData3D() = default;

std::shared_ptr<const PointCloudData3D> PointCloudData3D::create(const Points& cloud) {
    PointListCheck3D::checkColors("point clouds", cloud.colors, cloud.points.size());
    if (!cloud.normals.empty() && cloud.normals.size() != cloud.points.size()) {
        throw std::invalid_argument(std::format("The point clouds of 3D hold {} positions and {} normals. Give one for each point, or none.", cloud.points.size(), cloud.normals.size()));
    }

    PointOctree3D::Build build = PointOctree3D::build(cloud.points);
    std::vector<std::uint8_t> packed(build.order.size() * PointPacker3D::kPointBytes);
    std::vector<math::Vec3> points;
    std::vector<math::Color> colors;
    std::vector<math::Vec3> normals;
    for (const PointOctree3D::Node& node : build.octree.getNodes()) {
        points.clear();
        colors.clear();
        normals.clear();
        for (const std::uint32_t point : std::span(build.order).subspan(node.firstPoint, node.count)) {
            points.push_back(cloud.points[point]);
            if (!cloud.colors.empty()) {
                colors.push_back(cloud.colors[point]);
            }

            if (!cloud.normals.empty()) {
                normals.push_back(cloud.normals[point]);
            }
        }

        PointPacker3D::pack(node, points, colors, normals, std::span(packed).subspan(node.firstPoint * PointPacker3D::kPointBytes, node.count * PointPacker3D::kPointBytes));
    }

    return std::make_shared<const PointCloudData3D>(std::make_unique<const MemoryPointSource3D>(std::move(build.octree), !cloud.normals.empty(), std::move(packed)));
}

std::size_t PointCloudData3D::getPointCount() const noexcept {
    return source->getOctree().getPointCount();
}

std::size_t PointCloudData3D::getNodeCount() const noexcept {
    return source->getOctree().getNodes().size();
}

bool PointCloudData3D::hasNormals() const noexcept {
    return source->hasNormals();
}

math::Box3D PointCloudData3D::getBounds() const noexcept {
    const PointOctree3D::Node& root = source->getOctree().getNodes().front();
    return {root.corner, root.corner + math::Vec3{root.size, root.size, root.size}};
}

} // namespace haylen::graphics3d
