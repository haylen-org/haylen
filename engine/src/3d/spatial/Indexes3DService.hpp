#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <variant>
#include <vector>

#include "haylen/3d/spatial/AabbTree3D.hpp"
#include "haylen/3d/spatial/HashGrid3D.hpp"
#include "haylen/3d/spatial/Indexes3DProvider.hpp"
#include "haylen/3d/spatial/KdTree3D.hpp"
#include "haylen/3d/spatial/Octree3D.hpp"
#include "haylen/3d/spatial/SpatialRayHit3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/spatial/Neighbor.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::spatial3d {

// The provider of `haylen.spatial3d.Indexes3D`, which keeps the spatial indexes of plugins by their handles. An index ends once it is released or its owner ends.
class Indexes3DService final : public Indexes3DProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Indexes3DClient::Options& options) override;
    void release(HaylenHandle index) override;
    void set(HaylenHandle index, std::uint64_t id, math::Box3D bounds) override;
    void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenBox3D> bounds) override;
    void setSphere(HaylenHandle index, std::uint64_t id, math::Vec3 center, float radius) override;
    [[nodiscard]] bool removeEntry(HaylenHandle index, std::uint64_t id) override;
    void clear(HaylenHandle index) override;
    void build(HaylenHandle index) override;
    [[nodiscard]] std::uint64_t getCount(HaylenHandle index) override;
    void query(HaylenHandle index, math::Box3D area, HaylenSink entries) override;
    void querySphere(HaylenHandle index, math::Vec3 center, float radius, HaylenSink entries) override;
    void queryPoint(HaylenHandle index, math::Vec3 point, HaylenSink entries) override;
    void queryFrustum(HaylenHandle index, const math::Mat4& viewProjection, Indexes3DClient::DepthRange depthRange, HaylenSink entries) override;
    void raycast(HaylenHandle index, math::Vec3 from, math::Vec3 to, std::uint32_t limit, HaylenSink hits) override;
    void nearest(HaylenHandle index, math::Vec3 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) override;

  private:
    // An index with the owner that ends it and the lists that its queries fill, which keep their room between calls.
    struct Index {
        std::variant<AabbTree3D, HashGrid3D, KdTree3D, Octree3D> structure;
        core::Lifetime owner;
        std::vector<std::uint64_t> ids{};
        std::vector<math::Box3D> boxes{};
        std::vector<SpatialRayHit3D> hits{};
        std::vector<spatial::Neighbor> neighbors{};
    };

    // Makes the structure that the options name, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for options that it refuses.
    [[nodiscard]] static std::variant<AabbTree3D, HashGrid3D, KdTree3D, Octree3D> make(const Indexes3DClient::Options& options);

    // Returns the index of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended. A query holds its index until its last answer crossed, since the sink that takes them may release it.
    [[nodiscard]] std::shared_ptr<Index> find(HaylenHandle index);

    // Runs a query of an index into its list of ids and writes each id into the sink, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a k-d tree changed since its last build.
    template <typename Query> static void writeIds(Index& found, HaylenSink entries, const Query& query);

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::shared_ptr<Index>> indexes;
    HaylenHandle next = 1;
};

} // namespace haylen::spatial3d
