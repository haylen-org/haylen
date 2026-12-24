#pragma once

#include <cstdint>

#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Agents3DClient.hpp"
#include "haylen/3d/navigation/Agents3DProvider.hpp"
#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::navigation3d {

class Navigation3DPlugin;

// The provider of `haylen.navigation3d.Agents3D`, through which plugins send the agents of the 3D nodes on their way and hear what they do.
class Agents3DService final : public Agents3DProvider {
  public:
    explicit Agents3DService(Navigation3DPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose worlds hold the trees and whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] bool walkTo(std::uint64_t tree, std::uint64_t node, math::Vec3 point) override;
    void steer(std::uint64_t tree, std::uint64_t node, math::Vec3 velocity) override;
    void stop(std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] bool completeLink(std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] Agents3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node) override;
    void setFilter(std::uint64_t tree, std::uint64_t node, const AreaCosts3D& filter) override;
    [[nodiscard]] AreaCosts3D getFilter(std::uint64_t tree, std::uint64_t node) override;
    void listen(std::uint64_t tree, std::uint64_t node, Agents3DClient::Event event, HaylenCallback heard, HaylenOwner owner) override;

  private:
    // Returns the agent of a node, with the errors of `nodes::NodeKeys::requireComponent`.
    [[nodiscard]] Agent3D find(std::uint64_t tree, std::uint64_t node) const;

    Navigation3DPlugin& plugin;
    core::Engine* engine = nullptr;

    // The filter that the last `getFilter` answered with, whose costs the answer looks at.
    NavQueryFilter3D answeredFilter;
};

} // namespace haylen::navigation3d
