#pragma once

#include <memory>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/nodes/PrefabKindClient.hpp"
#include "haylen/nodes/PrefabKindsClient.hpp"
#include "haylen/nodes/PrefabKindsProvider.hpp"
#include "nodes/ContractPrefabKind.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

class NodesPlugin;

// The provider of `haylen.nodes.PrefabKinds`, which adds the kinds of plugins to those of the nodes plugin. A kind leaves once it is removed or its owner ends, after which nothing calls its object.
class PrefabKindsService final : public PrefabKindsProvider {
  public:
    explicit PrefabKindsService(NodesPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes and whose assets the kinds load, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of the kinds that are left once the plugin stops.
    void stop() {
        kinds.clear();
    }

    [[nodiscard]] HaylenHandle add(std::string_view assetType, PrefabKindClient kind, HaylenOwner owner) override;
    void remove(HaylenHandle kind) override;

  private:
    struct Added {
        std::shared_ptr<ContractPrefabKind> kind;
        core::Connection place;
    };

    static void leave(const Added& added);

    NodesPlugin& plugin;
    core::Engine* engine = nullptr;
    core::OwnedEntries<Added> kinds{&PrefabKindsService::leave};
};

} // namespace haylen::nodes
