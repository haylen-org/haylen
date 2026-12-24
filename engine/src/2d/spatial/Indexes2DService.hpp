#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <span>
#include <variant>
#include <vector>

#include "haylen/2d/spatial/AabbTree2D.hpp"
#include "haylen/2d/spatial/HashGrid2D.hpp"
#include "haylen/2d/spatial/Indexes2DProvider.hpp"
#include "haylen/2d/spatial/KdTree2D.hpp"
#include "haylen/2d/spatial/QuadTree2D.hpp"
#include "haylen/2d/spatial/SpatialRayHit2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/spatial/Neighbor.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::spatial2d {

// The provider of `haylen.spatial2d.Indexes2D`, which keeps the spatial indexes of plugins by their handles. An index ends once it is released or its owner ends.
class Indexes2DService final : public Indexes2DProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Indexes2DClient::Options& options) override;
    void release(HaylenHandle index) override;
    void set(HaylenHandle index, std::uint64_t id, math::Rect2D bounds) override;
    void setAll(HaylenHandle index, std::span<const uint64_t> ids, std::span<const HaylenRect> bounds) override;
    void setCircle(HaylenHandle index, std::uint64_t id, math::Vec2 center, float radius) override;
    [[nodiscard]] bool removeEntry(HaylenHandle index, std::uint64_t id) override;
    void clear(HaylenHandle index) override;
    void build(HaylenHandle index) override;
    [[nodiscard]] std::uint64_t getCount(HaylenHandle index) override;
    void query(HaylenHandle index, math::Rect2D area, HaylenSink entries) override;
    void queryCircle(HaylenHandle index, math::Vec2 center, float radius, HaylenSink entries) override;
    void queryPoint(HaylenHandle index, math::Vec2 point, HaylenSink entries) override;
    void raycast(HaylenHandle index, math::Vec2 from, math::Vec2 to, std::uint32_t limit, HaylenSink hits) override;
    void nearest(HaylenHandle index, math::Vec2 point, std::uint32_t count, float maxDistance, HaylenSink neighbors) override;

  private:
    // An index with the owner that ends it and the lists that its queries fill, which keep their room between calls.
    struct Index {
        std::variant<AabbTree2D, HashGrid2D, KdTree2D, QuadTree2D> structure;
        core::Lifetime owner;
        std::vector<std::uint64_t> ids{};
        std::vector<math::Rect2D> rects{};
        std::vector<SpatialRayHit2D> hits{};
        std::vector<spatial::Neighbor> neighbors{};
    };

    // Makes the structure that the options name, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for options that it refuses.
    [[nodiscard]] static std::variant<AabbTree2D, HashGrid2D, KdTree2D, QuadTree2D> make(const Indexes2DClient::Options& options);

    // Returns the index of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended. A query holds its index until its last answer crossed, since the sink that takes them may release it.
    [[nodiscard]] std::shared_ptr<Index> find(HaylenHandle index);

    // Runs a query of an index into its list of ids and writes each id into the sink, and throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a k-d tree changed since its last build.
    template <typename Query> static void writeIds(Index& found, HaylenSink entries, const Query& query);

    core::Engine* engine = nullptr;
    std::map<HaylenHandle, std::shared_ptr<Index>> indexes;
    HaylenHandle next = 1;
};

} // namespace haylen::spatial2d
