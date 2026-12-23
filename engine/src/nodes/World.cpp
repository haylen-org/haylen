#include "haylen/nodes/World.hpp"

#include <algorithm>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"

namespace haylen::nodes {

World::World(NodesPlugin& owner, std::uint32_t worldNumber, Passkey) : plugin(&owner), number(worldNumber) {}

World::~World() {
    endParts();
    lifetime.end();
}

std::shared_ptr<NodeTree> World::getTree(Dimension dimension) {
    std::shared_ptr<NodeTree>& tree = trees[indexOf(dimension)];
    if (!tree) {
        checkLive();
        tree = plugin->createTree(dimension, number);
    }

    return tree;
}

Node World::instantiate(const Prefab& prefab, const core::Json& overrides, const MissingNode::Listener& onMissing) {
    const std::shared_ptr<NodeTree> tree = getTree(prefab.getDimension());
    return prefab.instantiate(*tree, {}, overrides, plugin->getComponentTypes(), plugin->getPrefabKinds(), onMissing);
}

World::Part* World::findPart(std::string_view key) const noexcept {
    const auto found = std::ranges::find_if(parts, [key](const Entry& entry) { return entry.key == key; });
    return found != parts.end() ? found->part.get() : nullptr;
}

void World::setPart(std::string_view key, std::unique_ptr<Part> part) {
    checkLive();
    const auto found = std::ranges::find_if(parts, [key](const Entry& entry) { return entry.key == key; });
    if (found == parts.end()) {
        parts.push_back({.key = std::string(key), .part = std::move(part)});
        return;
    }

    found->part = std::move(part);
}

// The parts end first, so a physics world lets go of the bodies of the nodes before the nodes go.
void World::destroy() {
    if (destroyed) {
        return;
    }

    destroyed = true;
    endParts();

    std::exception_ptr failure;
    for (std::shared_ptr<NodeTree>& tree : trees) {
        if (!tree) {
            continue;
        }

        try {
            tree->clear();
        } catch (...) {
            if (!failure) {
                failure = std::current_exception();
            }
        }

        tree.reset();
    }

    lifetime.end();

    if (failure) {
        std::rethrow_exception(failure);
    }
}

void World::endParts() noexcept {
    while (!parts.empty()) {
        parts.pop_back();
    }
}

void World::checkLive() const {
    if (destroyed) {
        throw std::logic_error("The world is destroyed, so it holds no trees or parts anymore. Use the world of the scene that runs, or make a new one.");
    }
}

} // namespace haylen::nodes
