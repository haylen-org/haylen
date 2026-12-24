#pragma once

#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Shapes2DClient.hpp"
#include "haylen/2d/physics/Shapes2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/core/SlotMap.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::physics2d {

// The provider of `haylen.physics2d.Shapes2D`, which keeps the shapes that plugins make as handles until they release them or their owners end, and lends the collision shapes of bodies and queries to the backends of plugins. Each loan stays until its holder ends it, and the children of a compound that a backend read are lent with it. Backends read shapes on any thread, so a mutex guards the handles.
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
    ~Shapes2DService() override;

    Shapes2DService(const Shapes2DService&) = delete;
    Shapes2DService& operator=(const Shapes2DService&) = delete;

    // Takes the owners of the kernel, which turn the owners of shapes into their lifetimes, once the engine starts the plugin.
    void start(core::LifetimesService& owners) noexcept {
        lifetimes = &owners;
    }

    // Lets go of the shapes that plugins made once the plugin stops.
    void stop() noexcept;

    // Lends the shape and returns its handle, or 0 for no shape.
    [[nodiscard]] HaylenHandle lend(std::shared_ptr<const CollisionShape2D> shape);

    // Ends the loan of a handle with the children that were lent with it, and does nothing for 0.
    void endLoan(HaylenHandle handle) noexcept;

    // Returns the shape of a handle, or null for 0. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for a handle that no loan holds.
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> find(HaylenHandle handle) const;

    // Returns the shape of a handle. Throws as `find` does, also for 0.
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> require(HaylenHandle handle) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Shapes2DClient::Options& options) override;
    void release(HaylenHandle shape) override;
    [[nodiscard]] Shapes2DClient::Shape getShape(HaylenHandle shape) override;
    void readPoints(HaylenHandle shape, HaylenSink points) override;
    void readPiece(HaylenHandle shape, std::uint32_t piece, HaylenSink points) override;
    [[nodiscard]] Shapes2DClient::Child getChild(HaylenHandle shape, std::uint32_t index) override;

  private:
    struct Entry {
        std::shared_ptr<const CollisionShape2D> shape;
        std::vector<HaylenHandle> children{};

        // Whether a plugin made the shape, which only the plugin releases, and the connection that releases it when its owner ends.
        bool made = false;
        core::Connection ending{};
    };

    [[nodiscard]] CollisionShape2D::Geometry toGeometry(const Shapes2DClient::Options& options) const;
    [[nodiscard]] CollisionShape2D::Child toChild(const Shapes2DClient::Child& child) const;
    [[nodiscard]] std::shared_ptr<const CollisionShape2D> findLocked(HaylenHandle handle) const;
    void endLoanLocked(HaylenHandle handle) noexcept;
    static void writePoints(HaylenSink sink, const std::vector<math::Vec2>& points);

    core::LifetimesService* lifetimes = nullptr;
    mutable std::mutex mutex;
    core::SlotMap<Entry> entries;
};

} // namespace haylen::physics2d
