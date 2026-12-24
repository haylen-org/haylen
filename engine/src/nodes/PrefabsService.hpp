#pragma once

#include <cstdint>
#include <memory>
#include <string>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/nodes/BuildOutcome.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/PrefabsClient.hpp"
#include "haylen/nodes/PrefabsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

// The provider of `haylen.nodes.Prefabs`, through which plugins build the nodes of assets in the trees of the worlds. It keeps the builds over frames by their handles until each one answered how it ended.
class PrefabsService final : public PrefabsProvider {
  public:
    explicit PrefabsService(NodesPlugin& owner) noexcept : plugin(owner) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Gives up the builds that run once the plugin stops, so each one answers.
    void stop() {
        builds.clear();
    }

    [[nodiscard]] std::uint64_t instantiate(std::uint64_t tree, const PrefabsClient::Instance& instance) override;
    [[nodiscard]] HaylenHandle instantiateAsync(std::uint64_t tree, const PrefabsClient::Instance& instance, HaylenOwner owner, HaylenCallback built) override;
    void cancel(HaylenHandle build) override;

  private:
    // A build that has not answered yet. The end of its lifetime makes the nodes plugin take the nodes of the build away.
    struct Build {
        core::LifetimeSource running;
        core::ContractCallback built;
        HaylenHandle handle = 0;
        bool answered = false;
    };

    // What an instance asks for, in the values of the engine.
    struct Asked {
        std::shared_ptr<NodeTree> tree;
        std::shared_ptr<Prefab> prefab;
        NodesPlugin::InstanceOptions options;
    };

    // Reads an instance and holds its callback, which goes with the listener of the options. Throws `core::ContractError` for a tree, a parent or values that do not fit.
    [[nodiscard]] Asked ask(std::uint64_t tree, const PrefabsClient::Instance& instance) const;

    // Tells the plugin once how a build ended. A failure of its callback becomes an error of the engine.
    void answer(Build& build, BuildOutcome outcome, std::uint64_t root, const std::string& message) const;

    NodesPlugin& plugin;
    core::Engine* engine = nullptr;
    // clang-format off
    core::OwnedEntries<std::shared_ptr<Build>> builds{[this](const std::shared_ptr<Build>& build) {
        build->running.end();
        answer(*build, BuildOutcome::Cancelled, 0, {});
    }};
    // clang-format on
};

} // namespace haylen::nodes
