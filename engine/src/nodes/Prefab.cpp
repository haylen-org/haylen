#include "haylen/nodes/Prefab.hpp"

#include <algorithm>
#include <cstddef>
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

Prefab Prefab::of(const std::string& path, Dimension dimension) {
    return parse({{"dimension", static_cast<int>(dimension)}, {"prefab", path}});
}

std::vector<std::string> Prefab::findPrefabs(const core::Json& description) {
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

std::shared_ptr<const PrefabContent> Prefab::getContent(const PrefabKinds& kinds, std::vector<MissingNode>* missing) const {
    if (content && content->isCurrent()) {
        return content;
    }

    if (resolving) {
        throw std::invalid_argument("The prefab \"" + file + "\" holds itself through the prefabs that it names. Take one of them out.");
    }

    // A content without a part of its description serves this build alone, so the next one hears of the same changes.
    std::vector<MissingNode>* const lost = file.empty() ? missing : nullptr;
    const std::size_t known = lost != nullptr ? lost->size() : 0;
    std::shared_ptr<const PrefabContent> made;
    resolving = true;
    try {
        made = PrefabResolver::resolve(description, file, kinds, lost);
    } catch (const std::invalid_argument& failure) {
        resolving = false;
        throw std::invalid_argument(describe(file, failure.what()));
    } catch (...) {
        resolving = false;
        throw;
    }

    resolving = false;
    content = lost == nullptr || lost->size() == known ? made : nullptr;
    return made;
}

std::string Prefab::describe(const std::string& path, const std::string& reason) {
    return path.empty() ? reason : "The prefab \"" + path + "\" cannot be used. " + reason;
}

Node Prefab::instantiate(NodeTree& tree, const Node& parent, const core::Json& overrides, const ComponentTypes& types, const PrefabKinds& kinds, const MissingNode::Listener& onMissing) const {
    NodeSerializer::validateOverrides(overrides);
    std::vector<MissingNode> missing;
    std::vector<MissingNode>* const lost = onMissing ? &missing : nullptr;
    std::shared_ptr<const PrefabNode> plan = PrefabResolver::instantiate(getContent(kinds, lost), overrides, kinds, lost);
    std::ranges::for_each(missing, onMissing);
    return PrefabLoader::load(tree, parent, std::move(plan), dimension, types);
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
