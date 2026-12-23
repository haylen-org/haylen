#pragma once

#include <memory>
#include <vector>

#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/3d/procedural/Booleans3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::procedural3d {

// The provider of `haylen.procedural3d.Booleans3D`, which keeps the booleans of plugins in the order that they came.
class Booleans3DService final : public Booleans3DProvider {
  public:
    // Takes the owners of the kernel once the engine starts the plugin.
    void start(core::LifetimesClient lifetimes);
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(Boolean3DClient boolean, HaylenOwner owner) override;
    void remove(HaylenHandle boolean) override;
    [[nodiscard]] Boolean3DClient getLatest() override;

  private:
    std::unique_ptr<core::ContractRegistry<Boolean3DClient>> registry;
    std::vector<HaylenHandle> order;
};

} // namespace haylen::procedural3d
