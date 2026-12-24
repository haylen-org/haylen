#pragma once

#include <cstdint>
#include <memory>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/lighting/LightProbes3D.hpp"
#include "haylen/3d/lighting/LightProbes3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

class Graphics3DPlugin;

// The provider of `haylen.lighting3d.LightProbes3D`, which keeps the baked light of plugins by its handles until it is released or its owner ends and gives it to the components of grids.
class LightProbes3DService final : public lighting3d::LightProbes3DProvider {
  public:
    explicit LightProbes3DService(const Graphics3DPlugin& graphics) noexcept : plugin(graphics) {}

    // Takes the engine once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void stop() {
        probes.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const lighting3d::LightProbes3DClient::Options& options) override;
    void setOfComponent(HaylenHandle light, std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle light) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle light) override;

  private:
    [[nodiscard]] HaylenHandle add(const lighting3d::LightProbes3D& light, HaylenOwner owner);
    [[nodiscard]] const std::shared_ptr<lighting3d::LightProbes3D>& find(HaylenHandle light) const;

    const Graphics3DPlugin& plugin;
    core::Engine* engine = nullptr;

    // Each value stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<lighting3d::LightProbes3D>> probes{[](const std::shared_ptr<lighting3d::LightProbes3D>&) {}};
};

} // namespace haylen::graphics3d
