#pragma once

#include <cstdint>
#include <span>
#include <string_view>
#include <vector>

#include "3d/graphics/PointCloudSource3D.hpp"

namespace haylen::graphics3d {

// The points of a cloud that an app made, packed node by node in memory.
class MemoryPointSource3D final : public PointCloudSource3D {
  public:
    // Takes the packed points in the order of the octree.
    MemoryPointSource3D(PointOctree3D cloudOctree, bool normals, std::vector<std::uint8_t> packed);

    [[nodiscard]] std::string_view getFile() const noexcept override {
        return {};
    }
    void read(const PointOctree3D::Node& node, std::span<std::uint8_t> into) const override;
    [[nodiscard]] bool isWaiting(std::uint64_t) const noexcept override {
        return false;
    }

  private:
    std::vector<std::uint8_t> bytes;
};

} // namespace haylen::graphics3d
