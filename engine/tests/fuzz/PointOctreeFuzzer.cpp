#include <algorithm>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <stdexcept>
#include <vector>

#include "3d/graphics/PointOctree3D.hpp"

// The entry point libFuzzer calls with each input it generates, which reads as the table of the octree of a cloud whose first three bytes tell the count of its points. The reader may refuse a table only as one that no octree writes, and the nodes of a table that reads name points of the cloud and nodes after themselves alone, and write the table back.
extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    using haylen::graphics3d::PointOctree3D;
    constexpr std::size_t kCountBytes = 3;
    if (size < kCountBytes) {
        return 0;
    }

    const std::size_t points = std::size_t{data[0]} | std::size_t{data[1]} << 8U | std::size_t{data[2]} << 16U;
    const std::span<const std::uint8_t> table(data + kCountBytes, size - kCountBytes);
    PointOctree3D octree;
    try {
        octree = PointOctree3D::read(table, points, {}, 1.0F, "fuzz.glb");
    } catch (const std::runtime_error&) {
        return 0;
    }

    const std::span<const PointOctree3D::Node> nodes = octree.getNodes();
    for (std::size_t index = 0; index < nodes.size(); ++index) {
        const PointOctree3D::Node& node = nodes[index];
        const auto children = static_cast<std::size_t>(std::popcount(node.children));
        const bool inside = std::size_t{node.firstPoint} + node.count <= points;
        const bool after = children == 0 || (node.firstChild > index && node.firstChild + children <= nodes.size());
        if (!inside || !after || !(octree.getSpacing(node) > 0.0F)) {
            std::abort();
        }
    }

    const std::vector<std::uint8_t> written = octree.write();
    if (!std::ranges::equal(written, table)) {
        std::abort();
    }

    return 0;
}
