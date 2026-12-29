#include "nodes/PrefabLoader.hpp"

#include <algorithm>
#include <exception>
#include <iterator>
#include <ranges>
#include <span>
#include <stdexcept>
#include <string_view>
#include <utility>

#include "haylen/core/SimilarName.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/PropertyJson.hpp"
#include "nodes/DescriptionReader.hpp"

namespace haylen::nodes {

Node PrefabLoader::load(NodeTree& tree, const Node& parent, std::shared_ptr<const PrefabNode> description, Dimension dimension, const ComponentTypes& types) {
    requireTarget(tree, parent, dimension);
    NodeTree::HeldChildren held(tree);
    PrefabLoader loader(tree.shared_from_this(), parent, std::move(description), types, Root::AsDescribed, tree.getSpaceOrigin());
    while (!loader.advance()) {}

    held.complete(loader.getRoot());
    return loader.getRoot();
}

void PrefabLoader::requireTarget(const NodeTree& tree, const Node& parent, Dimension dimension) {
    if (dimension != tree.getDimension()) {
        throw std::invalid_argument("The description holds " + std::to_string(static_cast<int>(dimension)) + "D nodes, and the tree holds " + std::to_string(static_cast<int>(tree.getDimension())) + "D nodes.");
    }

    if (parent.isValid()) {
        static_cast<void>(tree.check(parent));
    }
}

PrefabLoader::PrefabLoader(std::shared_ptr<NodeTree> owner, const Node& parent, std::shared_ptr<const PrefabNode> description, const ComponentTypes& registry, Root rootState, const math::DVec3& askedOrigin) : tree(std::move(owner)), plan(std::move(description)), types(registry), state(rootState), origin(askedOrigin), under(parent.isValid() ? parent : Node{}) {
    checks.push_back({.node = plan.get(), .path = DescriptionReader::pathOf(*plan->keys, {})});
    builds.push_back({.node = plan.get(), .parent = under});
}

bool PrefabLoader::advance() {
    std::exception_ptr failure;
    try {
        return step();
    } catch (...) {
        failure = std::current_exception();
    }

    cancel();
    std::rethrow_exception(failure);
}

void PrefabLoader::cancel() {
    checks.clear();
    builds.clear();
    if (!complete && root.isValid()) {
        tree->discard(root);
    }
}

bool PrefabLoader::step() {
    if (!checks.empty()) {
        checkNext();
        return false;
    }

    if (!builds.empty()) {
        buildNext();
    }

    if (!builds.empty()) {
        return false;
    }

    // The root turns on after the loader let go of it, since what hears it may destroy it.
    complete = true;
    if (state == Root::OffUntilComplete && root.isValid() && plan->keys->value("enabled", true)) {
        root.setEnabled(true);
    }

    if (state == Root::OffUntilComplete && root.isValid() && under.isValid() && root.getParent() == under) {
        tree->announceChild(under, root);
    }

    return true;
}

void PrefabLoader::checkNext() {
    const Check check = std::move(checks.back());
    checks.pop_back();

    const std::span<const std::string_view> local = tree->getLocalKeys();
    for (const auto& [key, value] : check.node->keys->items()) {
        const bool known = std::ranges::find(kCommonKeys, key) != kCommonKeys.end() || std::ranges::find(local, key) != local.end();
        if (!known) {
            throw std::invalid_argument(DescriptionReader::describe(check.path, key) + " is unknown to " + std::to_string(static_cast<int>(tree->getDimension())) + "D nodes.");
        }
    }

    tree->checkLocal(*check.node->keys, check.path);
    if (const auto components = check.node->keys->find("components"); components != check.node->keys->end()) {
        checkComponents(*components, check.path);
    }

    for (const PrefabNode& child : check.node->children | std::views::reverse) {
        checks.push_back({.node = &child, .path = DescriptionReader::pathOf(*child.keys, check.path)});
    }
}

// The options of a component are read as the store reads them, so a description that passes adds its components unless a component refuses the values themselves, such as the path of an asset that is missing.
void PrefabLoader::checkComponents(const core::Json& components, const std::string& path) {
    for (const auto& [name, options] : components.items()) {
        const std::shared_ptr<const ComponentType> type = types.find(name);
        if (!type) {
            throw std::invalid_argument("The node \"" + path + "\" holds a \"" + name + "\" component, and no component type has that name. Register it in the component types of the nodes plugin." + core::SimilarName::ask(name, types.getTypes(), &ComponentType::getName));
        }

        if (!type->supports(tree->getDimension())) {
            throw std::invalid_argument("The node \"" + path + "\" holds a \"" + name + "\" component, which does not go on " + std::to_string(static_cast<int>(tree->getDimension())) + "D nodes.");
        }

        if (!options.is_object()) {
            throw std::invalid_argument("The options of the \"" + name + "\" component of the node \"" + path + "\" are an object of the values of its properties by their names.");
        }

        const core::TypeDescriptor& values = type->getValues();
        for (const auto& [key, value] : options.items()) {
            const core::TypeDescriptor::Property* property = values.findProperty(key);
            if (property == nullptr || !property->getFlags().serialize) {
                throw std::invalid_argument("The \"" + name + "\" component of the node \"" + path + "\" has no option \"" + key + "\"." + core::SimilarName::ask(key, values.getProperties(), [](const core::TypeDescriptor::Property& known) { return known.getFlags().serialize ? std::string_view(known.getName()) : std::string_view(); }));
            }

            static_cast<void>(PropertyJson::read(name, *property, value));
        }

        if (state == Root::OffUntilComplete) {
            std::ranges::copy_if(type->getAssets(options), std::back_inserter(assets), [](const ComponentType::Asset& asset) { return !asset.path.empty(); });
        }
    }
}

// A listener may take a node away while the rest of the nodes comes in, and the nodes under it stay out then.
void PrefabLoader::buildNext() {
    const Build next = std::move(builds.back());
    builds.pop_back();
    if (!(next.parent == Node{}) && !next.parent.isValid()) {
        return;
    }

    if (next.node->builder) {
        buildAsset(*next.node, next.parent);
    } else {
        buildNode(*next.node, next.parent);
    }
}

void PrefabLoader::buildNode(const PrefabNode& node, const Node& parent) {
    NodeTree::HeldChildren held(*tree);
    std::vector<std::string> tags;
    if (const auto found = node.keys->find("tags"); found != node.keys->end()) {
        tags = found->get<std::vector<std::string>>();
    }

    const auto data = node.keys->find("data");
    const std::string name = node.keys->value("name", std::string());
    const core::Json values = data != node.keys->end() ? *data : core::Json();
    const bool late = isLateRoot(node);
    const std::int32_t above = parent.isValid() ? static_cast<std::int32_t>(parent.getIndex()) : NodeTree::kNone;
    const std::uint32_t index = tree->insert(above, {.name = name, .enabled = !late && node.keys->value("enabled", true), .tags = tags, .data = values, .origin = getOrigin(node)});
    tree->readLocal(index, *node.keys);
    tree->markChanged(index);
    tree->moveFromOrigin(index, origin);

    const Node made = tree->handle(static_cast<std::int32_t>(index));
    setRoot(made);
    if (parent.isValid()) {
        tree->announceChild(parent, made);
    }

    if (const auto components = node.keys->find("components"); components != node.keys->end()) {
        tree->getComponents().load(made, *components, types);
    }

    queueChildren(node, made);
    held.announce(late ? made : Node{});
}

void PrefabLoader::buildAsset(const PrefabNode& node, const Node& parent) {
    const PrefabContent& content = *node.builder;
    NodeTree::HeldChildren held(*tree);
    const Node made = content.getBuild()(*tree, parent);
    setRoot(made);
    const bool late = isLateRoot(node);
    if (late) {
        root.setEnabled(false);
    }

    // Both trees walk the same way, so each live node meets its entry at the same place, since no listener reached a node of the asset yet.
    Placed placed;
    std::vector<std::pair<const PrefabNode*, Node>> walk{{&content.getRoot(), made}};
    while (!walk.empty()) {
        const auto [entry, live] = walk.back();
        walk.pop_back();
        placed.emplace(entry, live);
        const std::vector<Node> children = live.getChildren();
        if (children.size() != entry->children.size()) {
            throw std::logic_error("The asset \"" + content.getPath() + "\" built other nodes than its first copy. Reload it and build its copies again.");
        }

        for (std::size_t place = 0; place < children.size(); ++place) {
            walk.emplace_back(&entry->children[place], children[place]);
        }
    }

    adopt(node, made, content, placed);
    for (const auto& [entry, live] : placed) {
        if (live.isValid()) {
            tree->moveFromOrigin(live.getIndex(), origin);
        }
    }

    held.announce(late ? made : Node{});
}

void PrefabLoader::adopt(const PrefabNode& node, const Node& live, const PrefabContent& content, const Placed& placed) {
    if (!live.isValid()) {
        return;
    }

    const PrefabNode& entry = *content.findCounterpart(&node);
    tree->setOrigin(live.getIndex(), getOrigin(node));
    if (&node != &entry) {
        changeKeys(live, *node.keys, *entry.keys);
    }

    // An instance of the same asset that joins the node has a counterpart too, the root of the content, which is no child of the entry.
    std::unordered_map<const PrefabNode*, const PrefabNode*> kept;
    std::vector<const PrefabNode*> added;
    for (const PrefabNode& child : node.children) {
        const PrefabNode* counterpart = content.findCounterpart(&child);
        if (std::ranges::any_of(entry.children, [counterpart](const PrefabNode& held) { return &held == counterpart; })) {
            kept.emplace(counterpart, &child);
        } else {
            added.push_back(&child);
        }
    }

    for (const PrefabNode& child : entry.children) {
        Node held = placed.at(&child);
        const auto found = kept.find(&child);
        if (found != kept.end()) {
            adopt(*found->second, held, content, placed);
        } else if (held.isValid()) {
            held.destroy();
        }
    }

    for (const PrefabNode* child : added | std::views::reverse) {
        builds.push_back({.node = child, .parent = live});
    }
}

void PrefabLoader::changeKeys(const Node& live, const core::Json& keys, const core::Json& built) {
    // clang-format off
    const auto differs = [&keys, &built](std::string_view key) {
        const auto wanted = keys.find(key);
        const auto held = built.find(key);
        const bool named = wanted != keys.end();
        return named != (held != built.end()) || (named && *wanted != *held);
    };
    // clang-format on

    Node node = live;
    if (differs("name")) {
        node.setName(keys.value("name", std::string()));
    }

    if (differs("data")) {
        node.setData(keys.value("data", core::Json()));
    }

    if (differs("tags")) {
        for (const std::string& tag : node.getTags()) {
            node.removeTag(tag);
        }

        for (const std::string& tag : keys.value("tags", std::vector<std::string>())) {
            node.addTag(tag);
        }
    }

    if (std::ranges::any_of(tree->getLocalKeys(), differs)) {
        tree->readLocal(node.getIndex(), keys);
        tree->markChanged(node.getIndex());
    }

    if (differs("components")) {
        changeComponents(node, keys.value("components", core::Json::object()), built.value("components", core::Json::object()));
    }

    const bool held = state == Root::OffUntilComplete && node == root;
    if (differs("enabled") && !held) {
        node.setEnabled(keys.value("enabled", true));
    }
}

// A component of the asset keeps what no option names, such as the mesh of a model, and takes the options that differ.
void PrefabLoader::changeComponents(const Node& live, const core::Json& components, const core::Json& built) {
    ComponentStore& store = tree->getComponents();
    for (const std::shared_ptr<const ComponentType>& type : store.getTypes(live)) {
        if (type->findIn(built) != built.end() && type->findIn(components) == components.end()) {
            store.remove(live, *type);
        }
    }

    for (const auto& [name, options] : components.items()) {
        const std::shared_ptr<const ComponentType> type = types.find(name);
        const auto held = type->findIn(built);
        if (held == built.end()) {
            store.add(live, type, options);
            continue;
        }

        for (const auto& [key, value] : options.items()) {
            const auto before = held->find(key);
            if (before == held->end() || *before != value) {
                store.set(live, *type, key, PropertyJson::read(name, *type->getValues().findProperty(key), value));
            }
        }
    }
}

void PrefabLoader::queueChildren(const PrefabNode& node, const Node& parent) {
    for (const PrefabNode& child : node.children | std::views::reverse) {
        builds.push_back({.node = &child, .parent = parent});
    }
}

void PrefabLoader::setRoot(const Node& made) {
    if (root.getKey() == 0) {
        root = made;
    }
}

std::shared_ptr<const PrefabNode> PrefabLoader::getOrigin(const PrefabNode& node) const {
    return node.owner != nullptr ? std::shared_ptr<const PrefabNode>(plan, &node) : node.source;
}

} // namespace haylen::nodes
