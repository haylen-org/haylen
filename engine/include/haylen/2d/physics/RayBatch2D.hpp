#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/math/Ray2D.hpp"

namespace haylen::physics2d {

class WorldQueries2D;

// Rays that a 2D world casts together, with the closest hit of each one, which line up with the rays by index. The batch keeps its storage, so casting the same number of rays again allocates nothing, and the rays and hits move through float buffers in one call each, so thousands of rays need no call for each one.
class RayBatch2D final {
  public:
    static constexpr std::size_t kMaxRays = std::size_t{1} << 20;

    // The floats of a ray in `writeRays`: its origin, its unit direction and its length.
    static constexpr std::size_t kRayFloats = 5;

    // The floats of a hit in `readHits`: 1 for a hit and 0 for a miss, the distance, the point and the normal.
    static constexpr std::size_t kHitFloats = 6;

    // Sets the number of rays, keeping the rays it holds and adding rays of zero length. Throws `std::length_error` past `kMaxRays`.
    void resize(std::size_t count);
    [[nodiscard]] std::size_t size() const noexcept {
        return rays.size();
    }

    // Throws `std::out_of_range` for an index past the last ray.
    void setRay(std::size_t index, const math::Ray2D& ray);
    [[nodiscard]] const math::Ray2D& getRay(std::size_t index) const;

    // Sets every ray of the batch from five floats each, in order. Throws `std::invalid_argument` when the values hold fewer floats. A world checks the rays when it casts them.
    void writeRays(std::span<const float> values);

    // The closest hit of each ray from the last cast, or nothing for a ray that hit nothing.
    [[nodiscard]] const std::optional<RaycastHit2D>& getHit(std::size_t index) const;

    // Copies the hit of every ray into six floats each, in order. Throws `std::invalid_argument` when the values hold fewer floats.
    void readHits(std::span<float> values) const;

  private:
    friend class WorldQueries2D;

    void requireIndex(std::size_t index) const;

    std::vector<math::Ray2D> rays;
    std::vector<std::optional<RaycastHit2D>> hits;
};

} // namespace haylen::physics2d
