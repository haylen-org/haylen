#include "haylen/nodes/NodeSerializer.hpp"

#include <algorithm>
#include <exception>
#include <span>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"
#include "haylen/nodes/PropertyJson.hpp"
#include "nodes/DescriptionReader.hpp"

namespace haylen::nodes {

std::string NodeSerializer::describe(std::string_view path, std::string_view key) {
    return DescriptionReader::describe(path, key);
}

// The path of a node joins the names of the nodes above it, and a name that is no text reads as empty here, since its own check names it.
std::string NodeSerializer::pathOf(const core::Json& description, const std::string& parent) {
    const auto name = description.is_object() ? description.find("name") : description.end();
    const std::string own = description.is_object() && name != description.end() && name->is_string() ? name->get<std::string>() : std::string();
    return parent.empty() ? own : parent + "/" + own;
}

void NodeSerializer::validate(const core::Json& description) {
    if (!description.is_object()) {
        throw std::invalid_argument("A description of nodes must be an object.");
    }

    const auto dimension = description.find("dimension");
    if (dimension == description.end() || !dimension->is_number_integer() || (dimension->get<std::int64_t>() != 2 && dimension->get<std::int64_t>() != 3)) {
        throw std::invalid_argument("The root of a description of nodes names its \"dimension\", 2 or 3.");
    }

    validateNode(description, pathOf(description, {}), 1);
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
        throw std::invalid_argument(describe(path, "dimension") + " is for the root of a description alone.");
    }

    if (const auto name = description.find("name"); name != description.end() && !name->is_string()) {
        throw std::invalid_argument(describe(path, "name") + " must be a string.");
    }

    static_cast<void>(DescriptionReader::flag(description, "enabled", true, path));
    if (const auto tags = description.find("tags"); tags != description.end() && (!tags->is_array() || !std::ranges::all_of(*tags, [](const core::Json& tag) { return tag.is_string(); }))) {
        throw std::invalid_argument(describe(path, "tags") + " must be a list of strings.");
    }

    if (const auto components = description.find("components"); components != description.end() && !components->is_object()) {
        throw std::invalid_argument(describe(path, "components") + " must be an object of the options of each component by the name of its type.");
    }

    const auto children = description.find("children");
    if (children == description.end()) {
        return;
    }

    if (!children->is_array()) {
        throw std::invalid_argument(describe(path, "children") + " must be a list of descriptions.");
    }

    for (const core::Json& child : *children) {
        validateNode(child, pathOf(child, path), depth + 1);
    }
}

Node NodeSerializer::load(NodeTree& tree, const Node& parent, const core::Json& description, const ComponentTypes& types) {
    validate(description);
    const Dimension dimension = getDimension(description);
    if (dimension != tree.getDimension()) {
        throw std::invalid_argument("The description holds " + std::to_string(static_cast<int>(dimension)) + "D nodes, and the tree holds " + std::to_string(static_cast<int>(tree.getDimension())) + "D nodes.");
    }

    if (parent.isValid()) {
        static_cast<void>(tree.check(parent));
    }

    checkNode(tree, description, pathOf(description, {}), types);
    return loadNode(tree, parent, description, types);
}

void NodeSerializer::checkNode(const NodeTree& tree, const core::Json& description, const std::string& path, const ComponentTypes& types) {
    const std::span<const std::string_view> local = tree.getLocalKeys();
    for (const auto& [key, value] : description.items()) {
        const bool known = key == "dimension" || std::ranges::find(kCommonKeys, key) != kCommonKeys.end() || std::ranges::find(local, key) != local.end();
        if (!known) {
            throw std::invalid_argument(describe(path, key) + " is unknown to " + std::to_string(static_cast<int>(tree.getDimension())) + "D nodes.");
        }
    }

    tree.checkLocal(description, path);
    if (const auto components = description.find("components"); components != description.end()) {
        checkComponents(tree, *components, path, types);
    }

    if (const auto children = description.find("children"); children != description.end()) {
        for (const core::Json& child : *children) {
            checkNode(tree, child, pathOf(child, path), types);
        }
    }
}

// The options of a component are read as the store reads them, so a description that passes adds its components unless a component refuses the values themselves, such as the path of an asset that is missing.
void NodeSerializer::checkComponents(const NodeTree& tree, const core::Json& components, const std::string& path, const ComponentTypes& types) {
    for (const auto& [name, options] : components.items()) {
        const std::shared_ptr<const ComponentType> type = types.find(name);
        if (!type) {
            throw std::invalid_argument("The node \"" + path + "\" holds a \"" + name + "\" component, and no component type has that name. Register it in the component types of the nodes plugin.");
        }

        if (!type->supports(tree.getDimension())) {
            throw std::invalid_argument("The node \"" + path + "\" holds a \"" + name + "\" component, which does not go on " + std::to_string(static_cast<int>(tree.getDimension())) + "D nodes.");
        }

        if (!options.is_object()) {
            throw std::invalid_argument("The options of the \"" + name + "\" component of the node \"" + path + "\" are an object of the values of its properties by their names.");
        }

        const core::TypeDescriptor& values = type->getValues();
        for (const auto& [key, value] : options.items()) {
            const core::TypeDescriptor::Property* property = values.findProperty(key);
            if (property == nullptr || !property->getFlags().serialize) {
                throw std::invalid_argument("The \"" + name + "\" component of the node \"" + path + "\" has no option \"" + key + "\".");
            }

            static_cast<void>(PropertyJson::read(name, *property, value));
        }
    }
}

// A node that fails as its components or children load goes with every node under it, so a load leaves the tree as it was.
Node NodeSerializer::loadNode(NodeTree& tree, const Node& parent, const core::Json& description, const ComponentTypes& types) {
    std::vector<std::string> tags;
    if (const auto found = description.find("tags"); found != description.end()) {
        tags = found->get<std::vector<std::string>>();
    }

    const auto data = description.find("data");
    const std::string name = description.value("name", std::string());
    const core::Json values = data != description.end() ? *data : core::Json();
    const std::int32_t above = parent.isValid() ? static_cast<std::int32_t>(parent.getIndex()) : NodeTree::kNone;
    const std::uint32_t index = tree.insert(above, {.name = name, .enabled = description.value("enabled", true), .tags = tags, .data = values});
    tree.readLocal(index, description);
    tree.markChanged(index);

    Node node = tree.handle(static_cast<std::int32_t>(index));
    if (parent.isValid()) {
        tree.announceChild(parent, node);
    }

    std::exception_ptr failure;
    try {
        if (const auto components = description.find("components"); components != description.end()) {
            tree.getComponents().load(node, *components, types);
        }

        if (const auto children = description.find("children"); children != description.end()) {
            for (const core::Json& child : *children) {
                static_cast<void>(loadNode(tree, node, child, types));
            }
        }
    } catch (...) {
        failure = std::current_exception();
    }

    if (failure) {
        node.destroy();
        std::rethrow_exception(failure);
    }

    return node;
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

    NodeTree& tree = node.getTree();
    core::Json description = core::Json::object();
    if (!node.getName().empty()) {
        description["name"] = node.getName();
    }

    if (!node.isEnabled()) {
        description["enabled"] = false;
    }

    if (const std::vector<std::string> tags = node.getTags(); !tags.empty()) {
        description["tags"] = tags;
    }

    if (!node.getData().is_null()) {
        description["data"] = node.getData();
    }

    tree.writeLocal(node.getIndex(), description);
    if (core::Json components = tree.getComponents().save(node); !components.empty()) {
        description["components"] = std::move(components);
    }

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

} // namespace haylen::nodes
