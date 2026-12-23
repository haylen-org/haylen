#pragma once

#include <functional>
#include <string>

#include "haylen/core/Json.hpp"

namespace haylen::nodes {

// A node that an instance changes and its prefab does not hold, such as a node that an update of the app renamed or took away after a player saved the instance.
struct MissingNode {
    // Hears each one before the first node joins the tree, so whoever loads a save knows what of it finds no place.
    using Listener = std::function<void(const MissingNode& missing)>;

    // The file of the prefab, or an empty path for a prefab made in code.
    std::string prefab{};

    // The path of the names of the instance in its description.
    std::string instance{};

    // The path of the node from the root of the prefab, as the key `nodes` of the instance names it.
    std::string path{};

    // The changes that the instance makes to the node, or `false` for a node that it takes away.
    core::Json changes{};
};

} // namespace haylen::nodes
