#include "nodes/PrefabResolver.hpp"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "haylen/nodes/NodeSerializer.hpp"
#include "nodes/DescriptionReader.hpp"

namespace haylen::nodes {

std::shared_ptr<const PrefabContent> PrefabResolver::resolve(const core::Json& description, std::string path, const PrefabKinds& kinds, std::vector<MissingNode>* lost) {
    PrefabResolver resolver(NodeSerializer::getDimension(description), kinds, lost);
    PrefabNode root = resolver.makeNode(description, DescriptionReader::pathOf(description, {}), 1);
    return PrefabContent::create({.path = std::move(path), .dimension = resolver.dimension, .root = std::move(root), .uses = std::move(resolver.uses)});
}

std::shared_ptr<const PrefabNode> PrefabResolver::instantiate(const std::shared_ptr<const PrefabContent>& content, const core::Json& overrides, const PrefabKinds& kinds, std::vector<MissingNode>* lost) {
    if (overrides.empty()) {
        return {content, &content->getRoot()};
    }

    PrefabResolver resolver(content->getDimension(), kinds, lost);
    const std::string name = overrides.value("name", content->getRoot().keys->value("name", std::string()));
    return std::make_shared<const PrefabNode>(resolver.makeInstance(content, overrides, name, 1));
}

PrefabNode PrefabResolver::read(const core::Json& description) {
    const PrefabKinds none;
    PrefabResolver resolver(NodeSerializer::getDimension(description), none, nullptr);
    return resolver.makeNode(description, DescriptionReader::pathOf(description, {}), 1);
}

PrefabNode PrefabResolver::makeNode(const core::Json& description, const std::string& path, int level) {
    if (const auto prefab = description.find("prefab"); prefab != description.end()) {
        const auto options = description.find("prefabOptions");
        PrefabContent::Use use = kinds.open(prefab->get_ref<const std::string&>(), options != description.end() ? *options : core::Json::object());
        if (use.content->getDimension() != dimension) {
            throw std::invalid_argument("The node \"" + path + "\" lies among " + std::to_string(static_cast<int>(dimension)) + "D nodes, and its prefab \"" + prefab->get_ref<const std::string&>() + "\" holds " + std::to_string(static_cast<int>(use.content->getDimension())) + "D nodes.");
        }

        PrefabNode instance = makeInstance(use.content, description, path, level);
        const bool known = std::ranges::any_of(uses, [&use](const PrefabContent::Use& held) { return held.content == use.content; });
        if (!known) {
            uses.push_back(std::move(use));
        }

        return instance;
    }

    count(1, level, path);
    core::Json keys = core::Json::object();
    for (const auto& [key, value] : description.items()) {
        if (key != "dimension" && key != "children") {
            keys[key] = value;
        }
    }

    PrefabNode node{.keys = std::make_shared<const core::Json>(std::move(keys))};

    if (const auto children = description.find("children"); children != description.end()) {
        node.children.reserve(children->size());
        for (const core::Json& child : *children) {
            node.children.push_back(makeNode(child, DescriptionReader::pathOf(child, path), level + 1));
        }
    }

    return node;
}

// Every path names a node of the prefab as its file describes it, so all of them find their nodes before a change renames, moves or removes one.
PrefabNode PrefabResolver::makeInstance(const std::shared_ptr<const PrefabContent>& content, const core::Json& changes, const std::string& path, int level) {
    count(content->getNodeCount(), level + content->getDepth() - 1, path);
    PrefabNode root = PrefabContent::copy(content);
    std::vector<Target> targets;
    if (const auto nodes = changes.find("nodes"); nodes != changes.end()) {
        for (const auto& [name, keys] : nodes->items()) {
            const Found found = find(root, name);
            if (found.node == nullptr && missing != nullptr) {
                missing->push_back({.prefab = content->getPath(), .instance = path, .path = name, .changes = keys});
                continue;
            }

            if (found.node == nullptr) {
                throw std::invalid_argument("The node \"" + path + "\" changes the node \"" + name + "\" of its prefab, and the prefab has no node there. Write the path of names from the root of the prefab, without the name of the root.");
            }

            targets.push_back({.found = found, .path = path + "/" + name, .keys = &keys});
        }
    }

    Edits edits;
    change(root, changes, path, level, edits);
    for (const Target& target : targets) {
        if (*target.keys == false) {
            edits.removed.insert(target.found.node);
        } else {
            change(*target.found.node, *target.keys, target.path, level + target.found.levels, edits);
        }
    }

    if (!edits.added.empty() || !edits.removed.empty()) {
        applyEdits(root, edits);
    }

    return root;
}

void PrefabResolver::count(std::size_t added, int deepest, const std::string& path) {
    if (deepest > NodeSerializer::kMaxDepth) {
        throw std::invalid_argument("The description of the node \"" + path + "\" nests deeper than " + std::to_string(NodeSerializer::kMaxDepth) + " levels with the nodes of its prefabs.");
    }

    nodeCount += added;
    if (nodeCount > kMaxNodes) {
        throw std::invalid_argument("The description builds more than " + std::to_string(kMaxNodes) + " nodes with those of its prefabs, up to the node \"" + path + "\". Split it into prefabs that the app instantiates one by one.");
    }
}

void PrefabResolver::change(PrefabNode& node, const core::Json& changes, const std::string& path, int level, Edits& edits) {
    core::Json keys = *node.keys;
    for (const auto& [key, value] : changes.items()) {
        if (key == "dimension" || key == "prefab" || key == "prefabOptions" || key == "nodes") {
            continue;
        }

        if (key == "components") {
            mergeComponents(keys["components"], value);
        } else if (key == "children") {
            std::vector<PrefabNode>& added = edits.added[&node];
            for (const core::Json& child : value) {
                added.push_back(makeNode(child, DescriptionReader::pathOf(child, path), level + 1));
            }
        } else {
            keys[key] = value;
        }
    }

    node.keys = std::make_shared<const core::Json>(std::move(keys));
}

void PrefabResolver::mergeComponents(core::Json& components, const core::Json& changes) {
    if (components.is_null()) {
        components = core::Json::object();
    }

    for (const auto& [name, options] : changes.items()) {
        if (options == false) {
            components.erase(name);
            continue;
        }

        core::Json& merged = components[name];
        if (!merged.is_object() || !options.is_object()) {
            merged = options;
            continue;
        }

        for (const auto& [option, value] : options.items()) {
            merged[option] = value;
        }
    }
}

// The children settle before their list changes, since the edits name the nodes by where they stand.
void PrefabResolver::applyEdits(PrefabNode& node, Edits& edits) {
    std::vector<PrefabNode> kept;
    kept.reserve(node.children.size());
    for (PrefabNode& child : node.children) {
        if (!edits.removed.contains(&child)) {
            applyEdits(child, edits);
            kept.push_back(std::move(child));
        }
    }

    if (const auto added = edits.added.find(&node); added != edits.added.end()) {
        std::ranges::move(added->second, std::back_inserter(kept));
    }

    node.children = std::move(kept);
}

std::string_view PrefabResolver::getName(const PrefabNode& node) {
    const auto name = node.keys->find("name");
    return name != node.keys->end() ? std::string_view(name->get_ref<const std::string&>()) : std::string_view();
}

std::string PrefabResolver::getSegment(const PrefabNode& parent, std::size_t place) {
    const std::string_view name = getName(parent.children[place]);
    bool plain = !name.empty() && !name.starts_with('#') && name.find('/') == std::string_view::npos;
    for (std::size_t earlier = 0; plain && earlier < place; ++earlier) {
        plain = getName(parent.children[earlier]) != name;
    }

    return plain ? std::string(name) : "#" + std::to_string(place + 1);
}

PrefabResolver::Found PrefabResolver::find(PrefabNode& root, std::string_view path) {
    Found found{.node = &root};
    std::size_t begin = 0;
    while (found.node != nullptr && begin <= path.size()) {
        const std::size_t end = std::min(path.find('/', begin), path.size());
        found.node = findChild(*found.node, path.substr(begin, end - begin));
        ++found.levels;
        begin = end + 1;
    }

    return found;
}

PrefabNode* PrefabResolver::findChild(PrefabNode& parent, std::string_view segment) {
    if (segment.starts_with('#')) {
        std::size_t place = 0;
        const char* const last = segment.data() + segment.size();
        const auto [end, error] = std::from_chars(segment.data() + 1, last, place);
        return error == std::errc() && end == last && place >= 1 && place <= parent.children.size() ? &parent.children[place - 1] : nullptr;
    }

    const auto child = std::ranges::find_if(parent.children, [segment](const PrefabNode& candidate) { return !segment.empty() && getName(candidate) == segment; });
    return child != parent.children.end() ? &*child : nullptr;
}

} // namespace haylen::nodes
