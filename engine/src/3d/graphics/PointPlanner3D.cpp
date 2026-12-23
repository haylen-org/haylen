#include "3d/graphics/PointPlanner3D.hpp"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <limits>
#include <tuple>

#include "3d/graphics/PointPool3D.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::graphics3d {

bool PointPlanner3D::comesLater(const Candidate& left, const Candidate& right) noexcept {
    return std::tuple(left.gap, right.pick.cloud, right.pick.node) < std::tuple(right.gap, left.pick.cloud, left.pick.node);
}

// The row of the up axis of the view, without what a projection off its middle adds along its direction, gives the height of the view at a depth of 1.
PointPlanner3D::Lens PointPlanner3D::makeLens(const Sight& sight) {
    const math::Vec4 across = sight.clip.getRow(0);
    const math::Vec4 up = sight.clip.getRow(1);
    const math::Vec4 depth = sight.clip.getRow(3);
    const bool perspective = depth.getXyz().getLengthSquared() > 0.0F;
    const math::Vec3 forward = perspective ? depth.getXyz() : math::Vec3::cross(across.getXyz(), up.getXyz());
    const float scale = math::Vec3::projectOnPlane(up.getXyz(), forward).getLength() * sight.height * 0.5F;
    return {.frustum = math::Frustum3D::fromMatrix(sight.clip, math::Mat4::DepthRange::ZeroToOne), .depth = depth / scale};
}

float PointPlanner3D::measureGap(const Cloud& cloud, std::span<const Lens> views, const PointOctree3D::Node& node, float spacing) const noexcept {
    const math::Vec3 half{node.size * 0.5F, node.size * 0.5F, node.size * 0.5F};
    const math::Vec3 center = node.corner + half;
    const math::Box3D cube{node.corner, center + half};
    float widest = 0.0F;
    for (const Lens& lens : views) {
        const bool seen = lens.frustum.classify(cube) != math::Frustum3D::Containment::Outside;
        if (!seen && !cloud.castsShadows) {
            continue;
        }

        const float reach = (std::abs(lens.depth.x) + std::abs(lens.depth.y) + std::abs(lens.depth.z)) * half.x;
        const float pixel = math::Vec4::dot(lens.depth, math::Vec4::fromVec3(center, 1.0F)) - reach;
        const float gap = pixel > 0.0F ? spacing / pixel : std::numeric_limits<float>::infinity();
        widest = std::max(widest, seen ? gap : gap * kShadowShare);
    }

    return widest;
}

void PointPlanner3D::plan(std::span<const Cloud> clouds, const Limits& limits, std::vector<Pick>& picks) {
    picks.clear();
    lenses.clear();
    firstLenses.clear();
    heap.clear();

    // The root of a cloud that a view needs always comes, before the children of any other.
    for (std::size_t index = 0; index < clouds.size(); ++index) {
        const Cloud& cloud = clouds[index];
        const std::size_t first = lenses.size();
        firstLenses.push_back(first);
        std::ranges::transform(cloud.sights, std::back_inserter(lenses), &PointPlanner3D::makeLens);
        const PointOctree3D::Node& root = cloud.octree->getNodes().front();
        if (measureGap(cloud, std::span(lenses).subspan(first), root, root.size) > 0.0F) {
            heap.push_back({.pick = {.cloud = static_cast<std::uint32_t>(index)}, .gap = std::numeric_limits<float>::infinity()});
        }
    }

    std::ranges::make_heap(heap, comesLater);
    std::size_t points = 0;
    std::size_t blocks = 0;
    while (!heap.empty()) {
        std::ranges::pop_heap(heap, comesLater);
        const Pick pick = heap.back().pick;
        heap.pop_back();

        const Cloud& cloud = clouds[pick.cloud];
        const std::span<const PointOctree3D::Node> nodes = cloud.octree->getNodes();
        const PointOctree3D::Node& node = nodes[pick.node];
        points += node.count;
        blocks += PointPool3D::countBlocks(node.count);
        if (points > limits.points || blocks > limits.blocks) {
            return;
        }

        const auto place = static_cast<std::uint32_t>(picks.size());
        picks.push_back(pick);
        const float spacing = cloud.octree->getSpacing(node);
        const std::span<const Lens> views = std::span(lenses).subspan(firstLenses[pick.cloud], cloud.sights.size());
        std::uint32_t child = node.firstChild;
        for (std::uint8_t octant = 0; octant < 8; ++octant) {
            if ((node.children >> octant & 1U) == 0) {
                continue;
            }

            if (const float gap = measureGap(cloud, views, nodes[child], spacing); gap > cloud.pixelSpacing) {
                heap.push_back({.pick = {.cloud = pick.cloud, .node = child, .parent = place, .octant = octant}, .gap = gap});
                std::ranges::push_heap(heap, comesLater);
            }

            ++child;
        }
    }
}

} // namespace haylen::graphics3d
