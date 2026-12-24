#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics {

template <typename Batch> class BatchReads;

} // namespace haylen::physics

namespace haylen::physics3d {

class PhysicsWorld3D;

// Rays that a 3D world casts together, with the closest hit of each one, which line up with the rays by index. The batch keeps its storage, so casting the same number of rays again allocates nothing, and the rays and hits move through float buffers in one call each, so thousands of rays need no call for each one. A batch that a world casts in the background takes no change and gives no hit until the cast ends, since the threads of the cast write its hits.
class RayBatch3D final {
  public:
    static constexpr std::size_t kMaxRays = std::size_t{1} << 20;

    // The floats of a ray in `writeRays`: its origin, its unit direction and its length.
    static constexpr std::size_t kRayFloats = 7;

    // The floats of a hit in `readHits`: 1 for a hit and 0 for a miss, the distance, the point and the normal.
    static constexpr std::size_t kHitFloats = 8;

    // Sets the number of rays, keeping the rays it holds and adding rays of zero length. Throws `std::length_error` past `kMaxRays`.
    void resize(std::size_t count);
    [[nodiscard]] std::size_t size() const noexcept {
        return rays.size();
    }

    // Throws `std::out_of_range` for an index past the last ray, and `std::logic_error` while a world casts the batch.
    void setRay(std::size_t index, const math::Ray3D& ray);
    [[nodiscard]] const math::Ray3D& getRay(std::size_t index) const;

    // Sets every ray of the batch from seven floats each, in order. Throws `std::invalid_argument` when the values hold fewer floats, and `std::logic_error` while a world casts the batch. A world checks the rays when it casts them.
    void writeRays(std::span<const float> values);

    // The closest hit of each ray from the last cast, or nothing for a ray that hit nothing. Throws `std::logic_error` while a world casts the batch.
    [[nodiscard]] const std::optional<RaycastHit3D>& getHit(std::size_t index) const;

    // Copies the hit of every ray into eight floats each, in order. Throws `std::invalid_argument` when the values hold fewer floats, and `std::logic_error` while a world casts the batch.
    void readHits(std::span<float> values) const;

    [[nodiscard]] bool isCasting() const noexcept {
        return casting;
    }

  private:
    friend class PhysicsWorld3D;
    friend class physics::BatchReads<RayBatch3D>;

    void requireIndex(std::size_t index) const;
    void requireIdle() const;
    void requireHits() const;

    // Moves the rays and their hits to an origin moved by the offset.
    void shift(math::Vec3 offset) noexcept;

    std::vector<math::Ray3D> rays;
    std::vector<std::optional<RaycastHit3D>> hits;
    bool casting = false;
};

} // namespace haylen::physics3d
