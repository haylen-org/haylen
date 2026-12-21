#pragma once

#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/StageHookClient.hpp"
#include "haylen/core/StageHooksProvider.hpp"

namespace haylen::core {

class PluginScope;

// The provider of `haylen.core.StageHooks`, which places the hooks that plugins add while the app runs in the order of the stages of the plugin scope of the engine, by the same `before` and `after` as the hooks of the definitions of plugins.
class StageHooksService final : public StageHooksProvider {
  public:
    StageHooksService(PluginScope& plugins, LifetimesClient lifetimes);

    [[nodiscard]] HaylenHandle add(std::string_view stage, const StageHooksClient::Placement& placement, StageHookClient hook, HaylenOwner owner) override;
    void remove(HaylenHandle hook) override;

  private:
    PluginScope& scope;
    ContractRegistry<StageHookClient> entries;
};

} // namespace haylen::core
