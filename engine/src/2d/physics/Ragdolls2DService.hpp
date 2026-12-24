#pragma once

#include <optional>

#include "haylen/2d/physics/Ragdoll2D.hpp"
#include "haylen/2d/physics/Ragdolls2DClient.hpp"
#include "haylen/2d/physics/Ragdolls2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "physics/OwnedHandles.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::physics2d {

class Bodies2DService;
class Worlds2DService;

// The provider of `haylen.physics2d.Ragdolls2D`, through which plugins add ragdolls to the 2D worlds, find those that scripts and C++ made and reach their parts. A ragdoll is named by the body of its root part and lives while that body does.
class Ragdolls2DService final : public Ragdolls2DProvider {
  public:
    Ragdolls2DService(Worlds2DService& made, Bodies2DService& held) noexcept;

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Forgets the ragdolls, which go with their worlds, once the plugin stops.
    void stop();

    [[nodiscard]] Ragdolls2DClient::Options getDefaultOptions() noexcept override;
    [[nodiscard]] HaylenHandle add(HaylenHandle world, HaylenOwner owner, const Ragdolls2DClient::Options& options) override;
    void remove(HaylenHandle world, HaylenHandle ragdoll) override;
    void listRagdolls(HaylenHandle world, HaylenSink ragdolls) override;
    [[nodiscard]] HaylenHandle findOfBody(HaylenHandle world, HaylenHandle body) override;
    [[nodiscard]] Ragdolls2DClient::PartState getPart(HaylenHandle world, HaylenHandle ragdoll, Ragdolls2DClient::Part part) override;
    [[nodiscard]] float getMass(HaylenHandle world, HaylenHandle ragdoll) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle world, HaylenHandle ragdoll) override;
    [[nodiscard]] Ragdolls2DClient::RagdollOfWorld fromInstance(HaylenInstance instance) override;

  private:
    // A ragdoll of a plugin, which its owner ends until its last part is gone.
    struct Owned {
        Ragdoll2D ragdoll;

        [[nodiscard]] bool isValid() const noexcept;
        void destroy();
    };

    // Returns a ragdoll that lives. Throws as `Worlds2DService::require` does, and `core::ContractError` with `HAYLEN_RESULT_STALE` for a ragdoll that is gone.
    [[nodiscard]] Ragdoll2D require(HaylenHandle world, HaylenHandle ragdoll) const;

    // The body of the root part, which names the ragdoll.
    [[nodiscard]] static Body2D getRoot(const Ragdoll2D& ragdoll) noexcept {
        return ragdoll.getBody(Ragdoll2D::kRootPart);
    }

    Worlds2DService& worlds;
    Bodies2DService& bodies;
    core::Engine* engine = nullptr;
    physics::OwnedHandles<Owned> owned;

    // The ragdoll that `getInstance` handed out last, which its object reads until the next one.
    std::optional<Ragdoll2D> handed;
};

} // namespace haylen::physics2d
