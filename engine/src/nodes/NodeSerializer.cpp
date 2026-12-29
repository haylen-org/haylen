#include "haylen/nodes/NodeSerializer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PrefabContent.hpp"
#include "nodes/DescriptionReader.hpp"
#include "nodes/PrefabLoader.hpp"
#include "nodes/PrefabResolver.hpp"

namespace haylen::nodes {

void NodeSerializer::validate(const core::Json& description) {
    if (!description.is_object()) {
        throw std::invalid_argument("A description of nodes must be an object.");
    }

    const auto dimension = description.find("dimension");
    if (dimension == description.end() || !dimension->is_number_integer() || (dimension->get<std::int64_t>() != 2 && dimension->get<std::int64_t>() != 3)) {
        throw std::invalid_argument("The root of a description of nodes names its \"dimension\", 2 or 3.");
    }

    validateNode(description, DescriptionReader::pathOf(description, {}), 1);
}

void NodeSerializer::validateOverrides(const core::Json& overrides) {
    if (!overrides.is_object()) {
        throw std::invalid_argument("The overrides of a prefab must be an object of the keys of a description.");
    }

    constexpr std::array<std::string_view, 3> kFixedKeys{"dimension", "prefab", "prefabOptions"};
    for (const std::string_view key : kFixedKeys) {
        if (overrides.contains(key)) {
            throw std::invalid_argument("The overrides of a prefab change its nodes, so they take no \"" + std::string(key) + "\".");
        }
    }

    const std::string path = DescriptionReader::pathOf(overrides, {});
    validateKeys(overrides, path, 1);
    if (const auto nodes = overrides.find("nodes"); nodes != overrides.end()) {
        validateChanges(*nodes, path, 1);
    }
}

Dimension NodeSerializer::getDimension(const core::Json& description) {
    return description.at("dimension").get<std::int64_t>() == 2 ? Dimension::TwoD : Dimension::ThreeD;
}

void NodeSerializer::validateNode(const core::Json& description, const std::string& path, int depth) {
    if (depth > kMaxDepth) {
        throw std::invalid_argument("The description of the node \"" + path + "\" nests deeper than " + std::to_string(kMaxDepth) + " levels.");
    }

    if (!description.is_object()) {
        throw std::invalid_argument("The description of the node \"" + path + "\" must be an object.");
    }

    if (depth > 1 && description.contains("dimension")) {
        throw std::invalid_argument(DescriptionReader::describe(path, "dimension") + " is for the root of a description alone.");
    }

    validateKeys(description, path, depth);
    const auto prefab = description.find("prefab");
    const auto options = description.find("prefabOptions");
    const auto nodes = description.find("nodes");
    if (prefab == description.end()) {
        if (options != description.end() || nodes != description.end()) {
            throw std::invalid_argument(DescriptionReader::describe(path, options != description.end() ? "prefabOptions" : "nodes") + " is for a node that names its \"prefab\".");
        }

        return;
    }

    if (!prefab->is_string() || prefab->get_ref<const std::string&>().empty()) {
        throw std::invalid_argument(DescriptionReader::describe(path, "prefab") + " must be the path of a \".prefab\" file or of a model.");
    }

    if (options != description.end() && !options->is_object()) {
        throw std::invalid_argument(DescriptionReader::describe(path, "prefabOptions") + " must be an object.");
    }

    if (nodes != description.end()) {
        validateChanges(*nodes, path, depth);
    }
}

void NodeSerializer::validateKeys(const core::Json& description, const std::string& path, int depth) {
    if (const auto name = description.find("name"); name != description.end() && !name->is_string()) {
        throw std::invalid_argument(DescriptionReader::describe(path, "name") + " must be a string.");
    }

    static_cast<void>(DescriptionReader::flag(description, "enabled", true, path));
    if (const auto tags = description.find("tags"); tags != description.end() && (!tags->is_array() || !std::ranges::all_of(*tags, [](const core::Json& tag) { return tag.is_string(); }))) {
        throw std::invalid_argument(DescriptionReader::describe(path, "tags") + " must be a list of strings.");
    }

    if (const auto components = description.find("components"); components != description.end() && !components->is_object()) {
        throw std::invalid_argument(DescriptionReader::describe(path, "components") + " must be an object of the options of each component by the name of its type.");
    }

    const auto children = description.find("children");
    if (children == description.end()) {
        return;
    }

    if (!children->is_array()) {
        throw std::invalid_argument(DescriptionReader::describe(path, "children") + " must be a list of descriptions.");
    }

    for (const core::Json& child : *children) {
        validateNode(child, DescriptionReader::pathOf(child, path), depth + 1);
    }
}

void NodeSerializer::validateChanges(const core::Json& nodes, const std::string& path, int depth) {
    if (!nodes.is_object()) {
        throw std::invalid_argument(DescriptionReader::describe(path, "nodes") + " must be an object of the changes of each node of the prefab by its path.");
    }

    constexpr std::array<std::string_view, 4> kRootKeys{"dimension", "prefab", "prefabOptions", "nodes"};
    for (const auto& [target, changes] : nodes.items()) {
        if (changes == false) {
            continue;
        }

        const std::string changed = path + "/" + target;
        if (!changes.is_object()) {
            throw std::invalid_argument("The changes of the node \"" + changed + "\" must be an object of keys, or false to take the node away.");
        }

        for (const std::string_view key : kRootKeys) {
            if (changes.contains(key)) {
                throw std::invalid_argument(DescriptionReader::describe(changed, key) + " is not for the changes of a node of a prefab. Name a prefab in a child, and change the nodes of a nested prefab by their whole path.");
            }
        }

        validateKeys(changes, changed, depth + 1);
    }
}

Node NodeSerializer::load(NodeTree& tree, const Node& parent, const core::Json& description, const ComponentTypes& types, const PrefabKinds& kinds, const MissingNode::Listener& onMissing) {
    validate(description);
    std::vector<MissingNode> missing;
    const std::shared_ptr<const PrefabContent> content = PrefabResolver::resolve(description, {}, kinds, onMissing ? &missing : nullptr);
    std::ranges::for_each(missing, onMissing);
    return PrefabLoader::load(tree, parent, {content, &content->getRoot()}, content->getDimension(), types);
}

core::Json NodeSerializer::save(const Node& node) {
    core::Json description = saveNode(node, 1);
    description["dimension"] = static_cast<int>(node.getTree().getDimension());
    return description;
}

core::Json NodeSerializer::saveNode(const Node& node, int depth) {
    if (depth > kMaxDepth) {
        throw std::invalid_argument("The description of the node \"" + node.getPath() + "\" nests deeper than " + std::to_string(kMaxDepth) + " levels.");
    }

    if (const PrefabContent* content = PrefabContent::findInstanced(node.getTree().getOrigin(node.getIndex()).get())) {
        return saveInstance(node, *content, depth);
    }

    core::Json description = saveKeys(node, core::Json::object());
    const std::vector<Node> children = node.getChildren();
    if (!children.empty()) {
        core::Json list = core::Json::array();
        for (const Node& child : children) {
            list.push_back(saveNode(child, depth + 1));
        }

        description["children"] = std::move(list);
    }

    return description;
}

core::Json NodeSerializer::saveInstance(const Node& node, const PrefabContent& content, int depth) {
    core::Json description = saveKeys(node, *content.getRoot().keys);
    description["prefab"] = node.getTree().getComponents().refer(content.getPath());
    if (!content.getOptions().empty()) {
        description["prefabOptions"] = content.getOptions();
    }

    core::Json nodes = core::Json::object();
    std::vector<Step> steps;
    if (core::Json added = saveChildren(node, content.getRoot(), content, steps, depth, nodes); !added.empty()) {
        description["children"] = std::move(added);
    }

    if (!nodes.empty()) {
        description["nodes"] = std::move(nodes);
    }

    return description;
}

// The children that stand in the order of the prefab are those of the prefab. A child that breaks that order, such as a second copy of one, joins the instance as a node of its own.
core::Json NodeSerializer::saveChildren(const Node& node, const PrefabNode& entry, const PrefabContent& content, std::vector<Step>& steps, int depth, core::Json& nodes) {
    core::Json added = core::Json::array();
    std::size_t next = 0;
    // clang-format off
    const auto remove = [&entry, &steps, &nodes](std::size_t begin, std::size_t end) {
        for (std::size_t place = begin; place < end; ++place) {
            steps.push_back({.parent = &entry, .place = place});
            nodes[joinSteps(steps)] = false;
            steps.pop_back();
        }
    };
    // clang-format on

    for (const Node& child : node.getChildren()) {
        const PrefabNode* counterpart = content.findCounterpart(child.getTree().getOrigin(child.getIndex()).get());
        std::size_t place = next;
        while (counterpart != nullptr && place < entry.children.size() && &entry.children[place] != counterpart) {
            ++place;
        }

        if (counterpart == nullptr || place == entry.children.size()) {
            added.push_back(saveNode(child, depth + 1));
            continue;
        }

        remove(next, place);
        next = place + 1;
        steps.push_back({.parent = &entry, .place = place});
        core::Json changes = saveKeys(child, *counterpart->keys);
        if (core::Json joined = saveChildren(child, *counterpart, content, steps, depth + 1, nodes); !joined.empty()) {
            changes["children"] = std::move(joined);
        }

        if (!changes.empty()) {
            nodes[joinSteps(steps)] = std::move(changes);
        }

        steps.pop_back();
    }

    remove(next, entry.children.size());
    return added;
}

std::string NodeSerializer::joinSteps(const std::vector<Step>& steps) {
    std::string path;
    for (const Step& step : steps) {
        path += path.empty() ? "" : "/";
        path += PrefabResolver::getSegment(*step.parent, step.place);
    }

    return path;
}

core::Json NodeSerializer::saveKeys(const Node& node, const core::Json& base) {
    core::Json description = core::Json::object();
    if (node.getName() != base.value("name", std::string())) {
        description["name"] = node.getName();
    }

    if (node.isEnabled() != base.value("enabled", true)) {
        description["enabled"] = node.isEnabled();
    }

    // The tags of a node are a set, so their order is no change.
    const std::vector<std::string> tags = node.getTags();
    const std::vector<std::string> before = base.value("tags", std::vector<std::string>());
    if (!std::ranges::is_permutation(tags, before)) {
        description["tags"] = tags;
    }

    // Data that went saves as an empty object, since a null leaves a table of Lua.
    if (const core::Json& data = node.getData(); data != base.value("data", core::Json())) {
        description["data"] = data.is_null() ? core::Json::object() : data;
    }

    node.getTree().writeLocal(node.getIndex(), description, base);
    saveComponents(node, base.value("components", core::Json::object()), description);
    return description;
}

void NodeSerializer::saveComponents(const Node& node, const core::Json& base, core::Json& description) {
    const ComponentStore& store = node.getTree().getComponents();
    core::Json components = core::Json::object();
    for (const auto& [name, options] : base.items()) {
        components[name] = false;
    }

    for (const std::shared_ptr<const ComponentType>& type : store.getTypes(node)) {
        const auto built = type->findIn(base);
        const std::string name = built != base.end() ? built.key() : type->getKey();
        core::Json options = built != base.end() ? store.saveChanges(node, *type, *built) : store.save(node, *type);
        if (built != base.end() && options.empty()) {
            components.erase(name);
        } else {
            components[name] = std::move(options);
        }
    }

    if (!components.empty()) {
        description["components"] = std::move(components);
    }
}

} // namespace haylen::nodes
