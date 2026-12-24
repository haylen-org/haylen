#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/lighting/LightProfiles3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::core {
class Engine;
}

namespace haylen::graphics3d {

// The provider of `haylen.lighting3d.LightProfiles3D`, which keeps the profiles of plugins by their handles until they are released or their owners end.
class LightProfiles3DService final : public lighting3d::LightProfiles3DProvider {
  public:
    // Takes the engine once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    void stop() {
        profiles.clear();
    }

    // Returns the profile of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] const lighting3d::LightProfile3D& get(HaylenHandle profile) const;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const lighting3d::LightProfiles3DClient::Options& options) override;
    [[nodiscard]] HaylenHandle read(HaylenOwner owner, std::string_view text, std::string_view name) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle profile) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle profile) override;

  private:
    [[nodiscard]] HaylenHandle add(const lighting3d::LightProfile3D& profile, HaylenOwner owner);

    core::Engine* engine = nullptr;

    // Each profile stands at an address of its own, which an instance of the contract names for as long as the handle holds it.
    core::OwnedEntries<std::shared_ptr<lighting3d::LightProfile3D>> profiles{[](const std::shared_ptr<lighting3d::LightProfile3D>&) {}};
};

} // namespace haylen::graphics3d
