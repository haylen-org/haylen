#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/ContractAsset.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/nodes/Node.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "haylen/nodes/PrefabKindClient.hpp"
#include "haylen/nodes/PrefabKinds.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class Engine;
}

namespace haylen::nodes {

class NodesPlugin;

// A kind of prefab that a plugin adds through `haylen.nodes.PrefabKinds`: it loads the assets of its type, asks the plugin for the nodes of each one and shares them among the instances, until the file of the asset changes or the kind ends.
class ContractPrefabKind final {
  public:
    // The engine and the nodes outlive the kind, and the object of the plugin lasts until `end`.
    ContractPrefabKind(core::Engine& engine, NodesPlugin& plugin, std::string assetType, PrefabKindClient builder);

    ContractPrefabKind(const ContractPrefabKind&) = delete;
    ContractPrefabKind& operator=(const ContractPrefabKind&) = delete;

    // Returns the entry of the registry, which holds the kind.
    [[nodiscard]] static PrefabKinds::Kind makeKind(const std::shared_ptr<ContractPrefabKind>& kind);

    // Ends the kind, after which it never calls the plugin and its contents build no more nodes.
    void end() noexcept;

  private:
    // What the nodes come from. The builds of a content share it, so the asset stays loaded while an instance may ask for more nodes.
    struct Source {
        std::string path;
        core::Json options;
        core::Variant values;
        std::shared_ptr<void> asset;

        // Null for a type of the engine, whose value has no form in the contract.
        std::shared_ptr<assets::ContractAsset> value;
    };

    // The nodes of an asset with its options, which last while an instance or a prefab holds them.
    struct Entry {
        std::shared_ptr<const Source> source;
        std::weak_ptr<const PrefabContent> content;
    };

    [[nodiscard]] static PrefabContent::Use open(const std::shared_ptr<ContractPrefabKind>& kind, std::string_view path, const core::Json& options);
    [[nodiscard]] Source load(std::string_view path, const core::Json& options) const;
    [[nodiscard]] Dimension readDimension(const Source& source) const;

    // Asks the plugin for the nodes and returns their root. Throws `std::invalid_argument` as `requireRunning` does and for an answer that is not the one node that the plugin added under the parent.
    [[nodiscard]] Node build(const Source& source, NodeTree& tree, const Node& parent) const;

    // Throws `std::invalid_argument` for a kind that ended.
    void requireRunning(const Source& source) const;
    [[nodiscard]] static PrefabKindClient::Source describe(const Source& source);

    // Lets go of the nodes of a file that changed, so the next instances build those of the new one.
    void retire(std::string_view path) noexcept;

    NodesPlugin& nodes;
    assets::Manager& manager;
    std::string type;
    PrefabKindClient client;
    std::vector<Entry> entries;
    bool ended = false;
    core::LifetimeSource listening;
};

} // namespace haylen::nodes
