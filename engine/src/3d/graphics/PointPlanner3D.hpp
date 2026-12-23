#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "3d/graphics/PointOctree3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Picks the nodes of every point cloud that the views of a frame need, the ones whose parents leave the widest gaps on the screen first, until every cloud is as dense as it asks for or the points that the clouds may draw together run out. What it picks follows from the views and the clouds alone, so views that hold still keep their nodes.
class PointPlanner3D final {
  public:
    static constexpr std::uint32_t kNone = 0xFFFFFFFFU;

    // A view of one cloud, by the matrix that takes the space of the cloud to the clip space of the view, with depth from 0 to 1, and the height of the view in pixels.
    struct Sight {
        math::Mat4 clip{};
        float height = 0.0F;

        friend bool operator==(const Sight&, const Sight&) = default;
    };

    // A cloud with its views, the widest gap between its points that it leaves on the screen in pixels, and whether it casts shadows, for which the nodes outside its views stay too with `kShadowShare` of their detail.
    struct Cloud {
        const PointOctree3D* octree = nullptr;
        std::span<const Sight> sights{};
        float pixelSpacing = 0.0F;
        bool castsShadows = false;
    };

    // The most points that the clouds draw together, and the most blocks of a pool that their nodes take.
    struct Limits {
        std::size_t points = 0;
        std::size_t blocks = 0;
    };

    // A node of a cloud with its octant in its parent and the place of its parent among the picks, which always comes before it, or `kNone` for a root.
    struct Pick {
        std::uint32_t cloud = 0;
        std::uint32_t node = 0;
        std::uint32_t parent = kNone;
        std::uint8_t octant = 0;
    };

    void plan(std::span<const Cloud> clouds, const Limits& limits, std::vector<Pick>& picks);

  private:
    static constexpr float kShadowShare = 0.125F;

    // What a view of a cloud tells about a cube: whether it sees the cube, how much of the space of the cloud a pixel covers at the depth of a place, and the place of its eye, which a view without perspective lacks.
    struct Lens {
        math::Frustum3D frustum{};
        math::Vec4 depth{};
        std::optional<math::Vec3> eye{};
    };

    struct Candidate {
        Pick pick{};
        float gap = 0.0F;
    };

    // The order of the heap, whose first candidate is the root that covers the most of a view, and once every root left it the node whose parent leaves the widest gap, where the order of the clouds and of their nodes settles equal ones.
    [[nodiscard]] static bool comesLater(const Candidate& left, const Candidate& right) noexcept;

    [[nodiscard]] static Lens makeLens(const Sight& sight);

    // How much of the space of the cloud a pixel covers in the part of a cube nearest to the view, or 0 and less where the cube reaches the eye. A cube that the view leaves out counts by its distance to the eye, since beside and behind the view its depth says nothing about how near its shadows fall, and one around the eye as if it stood half its size away.
    [[nodiscard]] static float measurePixel(const Lens& lens, math::Vec3 center, float half, bool seen) noexcept;

    // The pixels between points that lie `spacing` apart in the part of the cube nearest to a view, or 0 where no view needs the cube.
    [[nodiscard]] float measureGap(const Cloud& cloud, std::span<const Lens> views, const PointOctree3D::Node& node, float spacing) const noexcept;

    std::vector<Lens> lenses;

    // Where the views of each cloud start among the lenses.
    std::vector<std::size_t> firstLenses;
    std::vector<Candidate> heap;
};

} // namespace haylen::graphics3d
