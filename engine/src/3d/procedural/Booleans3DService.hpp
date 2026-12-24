#pragma once

#include <memory>
#include <unordered_map>
#include <vector>

#include "haylen/3d/procedural/Boolean3DClient.hpp"
#include "haylen/3d/procedural/Booleans3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"

namespace haylen::procedural3d {

class GuardedBoolean3D;

// The provider of `haylen.procedural3d.Booleans3D`, which keeps the booleans of plugins in the order that they came.
class Booleans3DService final : public Booleans3DProvider {
  public:
    Booleans3DService();
    ~Booleans3DService() override;

    Booleans3DService(const Booleans3DService&) = delete;
    Booleans3DService& operator=(const Booleans3DService&) = delete;

    // Takes the owners of the kernel once the engine starts the plugin.
    void start(core::LifetimesClient lifetimes);

    // Removes every boolean once the plugin stops.
    void stop() noexcept;

    [[nodiscard]] HaylenHandle add(Boolean3DClient boolean, HaylenOwner owner) override;
    void remove(HaylenHandle boolean) override;
    [[nodiscard]] Boolean3DClient getLatest() override;

  private:
    void leave(HaylenHandle boolean) noexcept;

    std::unique_ptr<core::ContractRegistry<Boolean3DClient>> registry;
    std::vector<HaylenHandle> order;

    // The booleans as the engine hands them out, which stay after they left, since a job may still hold their clients.
    std::unordered_map<HaylenHandle, std::unique_ptr<GuardedBoolean3D>> guarded;
};

} // namespace haylen::procedural3d
