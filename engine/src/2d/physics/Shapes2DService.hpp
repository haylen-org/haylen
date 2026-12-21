#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Shapes2DClient.hpp"
#include "haylen/2d/physics/Shapes2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/SlotMap.hpp"

namespace haylen::physics2d {

// The provider of `haylen.physics2d.Shapes2D`, which lends the collision shapes of bodies and queries to the backends of plugins as handles. Each loan stays until its holder releases it, and the children of a compound that a backend reads are lent with the compound and released with it. Any thread may call it.
class Shapes2DService final : public Shapes2DProvider {
  public:
    // A loan for the length of one call, such as the shape of a query.
    class Loan final {
      public:
        Loan(Shapes2DService& owner, const CollisionShape2D& shape);
        ~Loan();

        Loan(const Loan&) = delete;
        Loan& operator=(const Loan&) = delete;

        [[nodiscard]] HaylenHandle getHandle() const noexcept {
            return handle;
        }

      private:
        Shapes2DService& service;
        HaylenHandle handle;
    };

    Shapes2DService() = default;

    // Lends the shape and returns its handle, or 0 for no shape.
    [[nodiscard]] HaylenHandle lend(std::shared_ptr<const CollisionShape2D> shape);

    // Ends the loan of a handle with the children that were lent with it, and does nothing for 0.
    void release(HaylenHandle handle) noexcept;

    // Returns the shape of a handle, or null for 0. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a handle that no loan holds.
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> find(HaylenHandle handle) const;

    [[nodiscard]] Shapes2DClient::Shape getShape(HaylenHandle shape) override;
    void readPoints(HaylenHandle shape, HaylenSink points) override;
    void readPiece(HaylenHandle shape, std::uint32_t piece, HaylenSink points) override;
    [[nodiscard]] Shapes2DClient::Child getChild(HaylenHandle shape, std::uint32_t index) override;

  private:
    struct Entry {
        std::shared_ptr<const CollisionShape2D> shape;
        std::vector<HaylenHandle> children;
    };

    // Returns the shape of a handle that a loan holds, which 0 never is.
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> require(HaylenHandle handle) const;
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> findLocked(HaylenHandle handle) const;
    void releaseLocked(HaylenHandle handle) noexcept;
    static void writePoints(HaylenSink sink, const std::vector<math::Vec2>& points);

    mutable std::mutex mutex;
    core::SlotMap<Entry> entries;
};

} // namespace haylen::physics2d
