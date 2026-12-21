#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/3d/spatial/Neighbor.hpp"
#include "haylen/3d/spatial/RayHit.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::spatial3d {

// Finds points near other points in a balanced k-d tree, the fastest structure for nearest-neighbor queries over entries that rarely change, such as the probes of a level or the stars of a sky. Entries are points with an optional radius, which queries treat as spheres. Changes take effect when `build` runs, and querying a tree changed since its last build throws `std::logic_error`. Queries follow the rules of `HashGrid`, with distances measured to the spheres.
class KdTree final {
  public:
    // Adds an entry, or moves an existing one.
    void set(std::uint64_t id, math::Vec3 point, float radius = 0.0F);

    // Sets every entry of the batch in order, each sphere giving the point and the radius of the id at the same position. It checks every entry before it sets any, so a batch with a wrong entry or counts that differ throws `std::invalid_argument` and changes nothing.
    void setAll(std::span<const std::uint64_t> ids, std::span<const math::Sphere3D> spheres);
    bool remove(std::uint64_t id);
    void clear() noexcept;

    // Rebuilds the tree from the current entries in time proportional to n log n.
    void build();
    [[nodiscard]] bool isBuilt() const noexcept {
        return built;
    }

    [[nodiscard]] bool contains(std::uint64_t id) const;
    [[nodiscard]] std::optional<math::Sphere3D> getSphere(std::uint64_t id) const;
    [[nodiscard]] std::size_t size() const noexcept {
        return entries.size();
    }

    void query(const math::Box3D& area, std::vector<std::uint64_t>& ids) const;
    void querySphere(const math::Sphere3D& sphere, std::vector<std::uint64_t>& ids) const;
    void queryPoint(math::Vec3 point, std::vector<std::uint64_t>& ids) const;
    void queryFrustum(const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
    void raycast(const math::Ray3D& ray, std::size_t limit, std::vector<RayHit>& hits) const;
    void nearest(math::Vec3 point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

  private:
    struct Entry {
        std::uint64_t id = 0;
        math::Sphere3D sphere;
    };

    // The part of the tree array a search visits, with the median of the range as its node.
    struct Range {
        std::size_t begin = 0;
        std::size_t end = 0;
        int depth = 0;

        [[nodiscard]] std::size_t getMiddle() const noexcept {
            return begin + (end - begin) / 2;
        }
        [[nodiscard]] Range getLower() const noexcept {
            return {.begin = begin, .end = getMiddle(), .depth = depth + 1};
        }
        [[nodiscard]] Range getUpper() const noexcept {
            return {.begin = getMiddle() + 1, .end = end, .depth = depth + 1};
        }
    };

    [[nodiscard]] static float along(math::Vec3 point, int depth) noexcept {
        const int axis = depth % 3;
        return axis == 0 ? point.x : (axis == 1 ? point.y : point.z);
    }
    static void setAlong(math::Vec3& point, int depth, float value) noexcept;
    static void requireEntry(math::Vec3 point, float radius);

    void requireBuilt() const;
    void split(Range range);

    // Visits every entry whose sphere may touch the box from low to high, pruning the halves the box does not reach. The limits may be infinite.
    template <typename Visit> void visitBox(Range range, math::Vec3 low, math::Vec3 high, Visit& visit) const;

    // Keeps the entries of the range that the frustum does not classify as outside, where `region` holds every sphere of the range.
    void collectVisible(Range range, const math::Box3D& region, const math::Frustum3D& frustum, std::vector<std::uint64_t>& ids) const;
    // Returns the regions of the lower and the upper half of a range, which hold every sphere of each half.
    [[nodiscard]] std::pair<math::Box3D, math::Box3D> splitRegion(Range range, const math::Box3D& region) const noexcept;

    // Casts against the range that the ray enters at `entry`, and its halves in the order the ray enters their regions.
    void collectCrossed(Range range, const math::Box3D& region, float entry, const math::Ray3D& ray, std::size_t limit, std::vector<RayHit>& hits) const;
    void collectNearest(Range range, math::Vec3 point, std::size_t count, float maxDistance, std::vector<Neighbor>& neighbors) const;

    std::unordered_map<std::uint64_t, Entry> entries;
    std::vector<Entry> tree;
    math::Box3D extent;
    float maxRadius = 0.0F;
    bool built = true;
};

} // namespace haylen::spatial3d
