#include "haylen/nodes/Prefab.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/nodes/NodeSerializer.hpp"
#include "nodes/PrefabLoader.hpp"
#include "nodes/PrefabResolver.hpp"

namespace haylen::nodes {

Prefab Prefab::parse(core::Json value, std::string path) {
    try {
        NodeSerializer::validate(value);
    } catch (const std::invalid_argument& failure) {
        throw std::invalid_argument(describe(path, failure.what()));
    }

    Prefab prefab;
    prefab.dimension = NodeSerializer::getDimension(value);
    prefab.description = std::move(value);
    prefab.file = std::move(path);
    return prefab;
}

std::vector<std::string> Prefab::getPrefabs() const {
    std::vector<std::string> found;
    collectPrefabs(description, found);
    std::ranges::sort(found);
    const auto repeated = std::ranges::unique(found);
    found.erase(repeated.begin(), repeated.end());
    return found;
}

void Prefab::collectPrefabs(const core::Json& description, std::vector<std::string>& found) {
    if (const auto prefab = description.find("prefab"); prefab != description.end()) {
        found.push_back(prefab->get<std::string>());
    }

    if (const auto children = description.find("children"); children != description.end()) {
        for (const core::Json& child : *children) {
            collectPrefabs(child, found);
        }
    }

    if (const auto nodes = description.find("nodes"); nodes != description.end()) {
        for (const core::Json& changes : *nodes) {
            if (changes.is_object()) {
                collectPrefabs(changes, found);
            }
        }
    }
}

std::shared_ptr<const PrefabContent> Prefab::getContent(const PrefabKinds& kinds) const {
    if (content && content->isCurrent()) {
        return content;
    }

    if (resolving) {
        throw std::invalid_argument("The prefab \"" + file + "\" holds itself through the prefabs that it names. Take one of them out.");
    }

    resolving = true;
    try {
        content = PrefabResolver::resolve(description, file, kinds);
    } catch (const std::invalid_argument& failure) {
        resolving = false;
        throw std::invalid_argument(describe(file, failure.what()));
    } catch (...) {
        resolving = false;
        throw;
    }

    resolving = false;
    return content;
}

std::string Prefab::describe(const std::string& path, const std::string& reason) {
    return path.empty() ? reason : "The prefab \"" + path + "\" cannot be used. " + reason;
}

Node Prefab::instantiate(NodeTree& tree, const Node& parent, const core::Json& overrides, const ComponentTypes& types, const PrefabKinds& kinds) const {
    NodeSerializer::validateOverrides(overrides);
    return PrefabLoader::load(tree, parent, PrefabResolver::instantiate(getContent(kinds), overrides, kinds), dimension, types);
}

void Prefab::reload(Prefab changed) {
    if (content) {
        content->retire();
        content.reset();
    }

    description = std::move(changed.description);
    dimension = changed.dimension;
}

} // namespace haylen::nodes
