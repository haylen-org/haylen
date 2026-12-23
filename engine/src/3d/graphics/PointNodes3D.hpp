#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "3d/graphics/PointOctree3D.hpp"

namespace haylen::graphics3d {

class PointCloudData3D;
class PointPool3D;

// Where the nodes of the data of a cloud lie in the pool of points, shared by every cloud that shows the data, and where each one stands in the table that the shader walks down.
class PointNodes3D final {
  public:
    // A row of the table, one texel for each place, as wide as `pointcloud3d.glsl` reads it.
    static constexpr int kTableWidth = 2048;

    // What a node waits for: nothing, its points on their way from the file, or points that never come.
    enum class Load : std::uint8_t {
        None,
        Reading,
        Failed,
    };

    explicit PointNodes3D(std::shared_ptr<const PointCloudData3D> cloud);

    [[nodiscard]] const std::shared_ptr<const PointCloudData3D>& getData() const noexcept {
        return data;
    }
    [[nodiscard]] const PointOctree3D& getOctree() const noexcept;

    // The first block of a node in the pool, or `PointPool3D::kNone`, which the pool writes.
    [[nodiscard]] std::uint32_t& getBlock(std::uint32_t node) noexcept {
        return blocks[node];
    }
    [[nodiscard]] Load getLoad(std::uint32_t node) const noexcept {
        return loads[node];
    }
    void setLoad(std::uint32_t node, Load value) noexcept {
        loads[node] = value;
        failed = failed || value == Load::Failed;
    }

    // Whether the points of a node never came.
    [[nodiscard]] bool hasFailed() const noexcept {
        return failed;
    }

    // The place of a node in the table: 0 for the root and then 8 for the octants of each node that has children, in the order of those nodes, which its rank counts.
    [[nodiscard]] std::uint32_t getTablePlace(std::uint32_t node) const noexcept {
        return tablePlaces[node];
    }
    [[nodiscard]] std::uint32_t getRank(std::uint32_t node) const noexcept {
        return ranks[node];
    }
    [[nodiscard]] int getTableRows() const noexcept;

    // The node in an octant of a node, which must have a child there.
    [[nodiscard]] std::uint32_t getChild(std::uint32_t node, std::size_t octant) const noexcept;

    // Lets go of every block that the nodes hold.
    void leave(PointPool3D& pool) noexcept;

  private:
    static constexpr std::size_t kOctants = 8;

    std::shared_ptr<const PointCloudData3D> data;
    std::vector<std::uint32_t> blocks;
    std::vector<std::uint32_t> tablePlaces;
    std::vector<std::uint32_t> ranks;
    std::vector<Load> loads;
    std::uint32_t tableSize = 1;
    bool failed = false;
};

} // namespace haylen::graphics3d
