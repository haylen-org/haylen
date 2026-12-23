#include "3d/graphics/PointNodes3D.hpp"

#include <bit>
#include <span>
#include <utility>

#include "3d/graphics/PointCloudSource3D.hpp"
#include "3d/graphics/PointPool3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"

namespace haylen::graphics3d {

PointNodes3D::PointNodes3D(std::shared_ptr<const PointCloudData3D> cloud) : data(std::move(cloud)) {
    const std::span<const PointOctree3D::Node> nodes = getOctree().getNodes();
    blocks.assign(nodes.size(), PointPool3D::kNone);
    loads.assign(nodes.size(), Load::None);
    tablePlaces.assign(nodes.size(), 0);
    ranks.assign(nodes.size(), 0);

    std::uint32_t parents = 0;
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const PointOctree3D::Node& node = nodes[index];
        if (node.children == 0) {
            continue;
        }

        std::uint32_t child = node.firstChild;
        for (std::uint32_t octant = 0; octant < kOctants; ++octant) {
            if ((node.children >> octant & 1U) != 0) {
                tablePlaces[child++] = tableSize + octant;
            }
        }

        ranks[index] = parents++;
        tableSize += kOctants;
    }
}

const PointOctree3D& PointNodes3D::getOctree() const noexcept {
    return data->getSource().getOctree();
}

int PointNodes3D::getTableRows() const noexcept {
    return static_cast<int>((tableSize + kTableWidth - 1) / kTableWidth);
}

std::uint32_t PointNodes3D::getChild(std::uint32_t node, std::size_t octant) const noexcept {
    const PointOctree3D::Node& parent = getOctree().getNodes()[node];
    const std::uint32_t before = parent.children & ((1U << octant) - 1U);
    return parent.firstChild + static_cast<std::uint32_t>(std::popcount(before));
}

void PointNodes3D::leave(PointPool3D& pool) noexcept {
    for (const std::uint32_t& block : blocks) {
        if (block != PointPool3D::kNone) {
            pool.release(block);
        }
    }
}

} // namespace haylen::graphics3d
