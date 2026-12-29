#pragma once

#include <memory>
#include <vector>

#include "haylen/core/Json.hpp"

namespace haylen::nodes {

class PrefabContent;

// One node of what a prefab builds, once the prefabs that its description names took their place in it. The nodes that came from another prefab know their counterpart there, so a saved instance writes only what differs from the file it names.
struct PrefabNode {
    // The keys of the description of the node, without its children and without the keys that name a prefab. The instances of a prefab share them, and only a node that an instance changes holds keys of its own.
    std::shared_ptr<const core::Json> keys;
    std::vector<PrefabNode> children{};

    // The node of the other prefab that this one is a copy of, or null for a node that the description itself holds.
    std::shared_ptr<const PrefabNode> source{};

    // The content whose tree holds the node, or null for a node of a single instance.
    const PrefabContent* owner = nullptr;

    // The content whose asset builds this node and the nodes under it, such as a model, or null for a node that its keys build.
    std::shared_ptr<const PrefabContent> builder{};
};

} // namespace haylen::nodes
