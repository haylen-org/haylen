#pragma once

#include <cstddef>
#include <memory>
#include <vector>

#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

class PointCloudSource3D;

// The points of a large cloud, such as the scan of a building, split into the nodes of an octree, whose first nodes hold few points spread over the whole cloud and whose deeper ones fill in the points between them, so `PointCloud3D` draws only what a view can tell apart. The points of an app stay in memory, 12 bytes for each one, and those of a model with the extension `HAYLEN_point_octree` stay in its file until a view needs them. The data never changes, and several clouds may show it.
class PointCloudData3D final {
  public:
    // The most points of one cloud.
    static constexpr std::size_t kMaxPoints = std::size_t{1} << 27U;

    // The points of an app with one color in sRGB and one normal for each point, or none, which leaves the points white, and without light. A point whose alpha is below one half does not draw.
    struct Points {
        std::vector<math::Vec3> points{};
        std::vector<math::Color> colors{};
        std::vector<math::Vec3> normals{};
    };

    // Splits the points into the octree, which takes about a second for a few million points, so a large cloud belongs on a worker, and any thread may do it. The octree puts the points in an order of its own and keeps one point of each cell of its finest grid, whose cells are about half a millionth of the longest side of the cloud wide. Throws `std::invalid_argument` for no points or more than `kMaxPoints`, for a position that is not finite and for colors or normals of another count than the points.
    [[nodiscard]] static std::shared_ptr<const PointCloudData3D> create(const Points& cloud);

    explicit PointCloudData3D(std::unique_ptr<const PointCloudSource3D> pointSource);
    ~PointCloudData3D();
    PointCloudData3D(const PointCloudData3D&) = delete;
    PointCloudData3D& operator=(const PointCloudData3D&) = delete;

    [[nodiscard]] std::size_t getPointCount() const noexcept;
    [[nodiscard]] std::size_t getNodeCount() const noexcept;
    [[nodiscard]] bool hasNormals() const noexcept;

    // The cube around the cloud.
    [[nodiscard]] math::Box3D getBounds() const noexcept;

    // Where the points of the nodes come from, which the drawing of the engine reads.
    [[nodiscard]] const PointCloudSource3D& getSource() const noexcept {
        return *source;
    }

  private:
    std::unique_ptr<const PointCloudSource3D> source;
};

} // namespace haylen::graphics3d
