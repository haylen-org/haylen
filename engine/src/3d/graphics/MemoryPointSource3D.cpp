#include "3d/graphics/MemoryPointSource3D.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include "3d/graphics/PointPacker3D.hpp"

namespace haylen::graphics3d {

MemoryPointSource3D::MemoryPointSource3D(PointOctree3D cloudOctree, bool normals, std::vector<std::uint8_t> packed) : PointCloudSource3D(std::move(cloudOctree), normals), bytes(std::move(packed)) {}

void MemoryPointSource3D::read(const PointOctree3D::Node& node, std::span<std::uint8_t> into) const {
    const std::span<const std::uint8_t> points = std::span(bytes).subspan(node.firstPoint * PointPacker3D::kPointBytes, node.count * PointPacker3D::kPointBytes);
    std::ranges::copy(points, into.begin());
}

} // namespace haylen::graphics3d
