#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>

#include "3d/graphics/PointOctree3D.hpp"

namespace haylen::graphics3d {

// The octree of a cloud with the place that the points of its nodes come from, which never changes once it is made, so workers read through it while the app draws.
class PointCloudSource3D {
  public:
    PointCloudSource3D(PointOctree3D cloudOctree, bool normals) : octree(std::move(cloudOctree)), hasNormalsValue(normals) {}
    virtual ~PointCloudSource3D() = default;
    PointCloudSource3D(const PointCloudSource3D&) = delete;
    PointCloudSource3D& operator=(const PointCloudSource3D&) = delete;

    [[nodiscard]] const PointOctree3D& getOctree() const noexcept {
        return octree;
    }
    [[nodiscard]] bool hasNormals() const noexcept {
        return hasNormalsValue;
    }

    // The file whose points stay in it until a view needs them, or an empty text for points in memory, which the frame thread reads at once.
    [[nodiscard]] virtual std::string_view getFile() const noexcept = 0;

    // Writes the points of a node as `PointPacker3D` packs them, for a file on a worker of the I/O pool. Throws `io::PackageReader::Waiting` where the bytes have not arrived yet and `std::runtime_error` for a file that ends early.
    virtual void read(const PointOctree3D::Node& node, std::span<std::uint8_t> into) const = 0;

    // Whether the bytes after an offset of the file, where a read stopped, have not arrived yet.
    [[nodiscard]] virtual bool isWaiting(std::uint64_t offset) const noexcept = 0;

  private:
    PointOctree3D octree;
    bool hasNormalsValue = false;
};

} // namespace haylen::graphics3d
