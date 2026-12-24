#include "ai/BehaviorTreesService.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <limits>
#include <stdexcept>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/ai/AiPlugin.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"

namespace haylen::ai {

BehaviorTreesService::Ticking::~Ticking() {
    service.active.pop_back();
}

BehaviorTreesService::Ticking BehaviorTreesService::enter(std::uint64_t node, BehaviorTree::Children& children, Blackboard& blackboard) {
    active.push_back({.node = node, .children = &children, .blackboard = &blackboard});
    return Ticking(*this);
}

// The trees whose owners ended leave with every new one, so the handles never pile up.
HaylenHandle BehaviorTreesService::create(HaylenOwner owner, const BehaviorTreesClient::Options& options) {
    std::erase_if(trees, [](const auto& entry) { return entry.second.owner.isEnded(); });
    if (!options.blackboard.isNil() && options.blackboard.getKind() != core::Variant::Kind::Map) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The blackboard of a behavior tree starts from a map of its values or from null.");
    }

    std::shared_ptr<BehaviorTree> made;
    try {
        made = std::make_shared<BehaviorTree>(readNode(options.description, 1));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    if (!options.blackboard.isNil()) {
        const auto keys = options.blackboard.getKeys();
        const auto values = options.blackboard.getValues();
        for (std::size_t index = 0; index < keys.size(); ++index) {
            made->getBlackboard().set(keys[index], values[index]);
        }
    }

    const HaylenHandle handle = next++;
    trees.emplace(handle, Held{.tree = std::move(made), .owner = engine->getKernel().getLifetimes().toLifetime(owner)});
    return handle;
}

void BehaviorTreesService::release(HaylenHandle tree) {
    static_cast<void>(find(tree));
    trees.erase(tree);
}

BehaviorStatus BehaviorTreesService::tick(HaylenHandle tree, float deltaSeconds) {
    const std::shared_ptr<BehaviorTree> found = find(tree);
    return found->tick(deltaSeconds);
}

void BehaviorTreesService::reset(HaylenHandle tree) {
    const std::shared_ptr<BehaviorTree> found = find(tree);
    found->reset();
}

const core::Variant& BehaviorTreesService::getValue(HaylenHandle tree, std::string_view key) {
    return readValue(find(tree)->getBlackboard(), key);
}

void BehaviorTreesService::setValue(HaylenHandle tree, std::string_view key, const core::Variant& value) {
    find(tree)->getBlackboard().set(std::string(key), value);
}

BehaviorStatus BehaviorTreesService::tickChild(std::uint64_t node, std::uint32_t index, float deltaSeconds) {
    Active& found = findActive(node);
    if (index >= found.children->size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The behavior node {} has {} children, so it has no child {}.", node, found.children->size(), index));
    }

    return found.children->tick(index, deltaSeconds);
}

void BehaviorTreesService::resetChild(std::uint64_t node, std::uint32_t index) {
    Active& found = findActive(node);
    if (index >= found.children->size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The behavior node {} has {} children, so it has no child {}.", node, found.children->size(), index));
    }

    found.children->reset(index);
}

const core::Variant& BehaviorTreesService::getNodeValue(std::uint64_t node, std::string_view key) {
    return readValue(*findActive(node).blackboard, key);
}

void BehaviorTreesService::setNodeValue(std::uint64_t node, std::string_view key, const core::Variant& value) {
    findActive(node).blackboard->set(std::string(key), value);
}

BehaviorTree::Node BehaviorTreesService::readNode(const core::Variant& description, int depth) const {
    if (depth > kMaxDepth) {
        throw std::invalid_argument(std::format("A behavior tree nests deeper than {} levels.", kMaxDepth));
    }

    const core::Variant* kindValue = description.getKind() == core::Variant::Kind::Map ? description.find("kind") : nullptr;
    if (kindValue == nullptr || kindValue->getKind() != core::Variant::Kind::String) {
        throw std::invalid_argument("The description of a behavior tree node is a map whose \"kind\" names the kind of the node, such as \"sequence\".");
    }

    // A kind with a dot is a kind of behavior node that a plugin added, which takes its options and its children.
    const std::string& kindName = kindValue->getString();
    if (kindName.find('.') != std::string::npos) {
        for (const std::string& key : description.getKeys()) {
            if (key != "kind" && key != "options" && key != "children") {
                throw std::invalid_argument(std::format("The description of the behavior node \"{}\" holds the key \"{}\", while a node of a plugin takes \"options\" and \"children\".", kindName, key));
            }
        }

        const core::Variant* options = description.find("options");
        return plugin.describeNode(kindName, options != nullptr ? *options : core::Variant{}, readChildren(description, depth));
    }

    const auto kind = core::EnumNames<BehaviorTree::Kind>::fromName(kindName);
    if (!kind || *kind == BehaviorTree::Kind::Condition || *kind == BehaviorTree::Kind::Action || *kind == BehaviorTree::Kind::Added) {
        throw std::invalid_argument(std::format("The description of a behavior tree names the kind \"{}\", while a plugin describes a composite, a decorator, \"wait\" or a kind of behavior node that a plugin added, such as \"combat.attack\".", kindName));
    }

    BehaviorTree::Node node{.kind = *kind};
    for (std::size_t index = 0; index < description.getKeys().size(); ++index) {
        const std::string& key = description.getKeys()[index];
        const core::Variant& value = description.getValues()[index];
        const bool counted = *kind == BehaviorTree::Kind::Parallel || *kind == BehaviorTree::Kind::Repeater || *kind == BehaviorTree::Kind::Retry;
        const bool timed = *kind == BehaviorTree::Kind::Cooldown || *kind == BehaviorTree::Kind::Timeout || *kind == BehaviorTree::Kind::Wait;
        if (key == "kind" || (key == "children" && *kind != BehaviorTree::Kind::Wait)) {
            continue;
        }

        if (key == "count" && counted) {
            node.count = readCount(value, kindName);
        } else if (key == "seconds" && timed) {
            node.seconds = readNumber(value, kindName, key);
        } else {
            throw std::invalid_argument(std::format("The description of a behavior tree node of the kind \"{}\" holds the key \"{}\", which its kind does not take.", kindName, key));
        }
    }

    node.children = readChildren(description, depth);
    if (*kind == BehaviorTree::Kind::Parallel && description.find("count") == nullptr) {
        node.count = static_cast<int>(node.children.size());
    }

    return node;
}

std::vector<BehaviorTree::Node> BehaviorTreesService::readChildren(const core::Variant& description, int depth) const {
    const core::Variant* children = description.find("children");
    if (children == nullptr || children->isNil()) {
        return {};
    }

    if (children->getKind() != core::Variant::Kind::List) {
        throw std::invalid_argument("The children of a behavior tree node are a list of the descriptions of the nodes.");
    }

    std::vector<BehaviorTree::Node> nodes;
    for (const core::Variant& child : children->getList()) {
        nodes.push_back(readNode(child, depth + 1));
    }

    return nodes;
}

int BehaviorTreesService::readCount(const core::Variant& value, std::string_view kind) {
    // A plugin whose language has one kind of number writes a whole number as one with a fraction of zero.
    double count = -1.0;
    if (value.getKind() == core::Variant::Kind::Integer) {
        count = static_cast<double>(value.getInteger());
    } else if (value.getKind() == core::Variant::Kind::Number) {
        count = value.getNumber();
    }

    constexpr int kMaximum = std::numeric_limits<int>::max();
    if (!(count >= 0.0 && count <= kMaximum) || count != std::floor(count)) {
        throw std::invalid_argument(std::format("The \"count\" of a behavior tree node of the kind \"{}\" is a whole number from 0 to {}.", kind, kMaximum));
    }

    return static_cast<int>(count);
}

float BehaviorTreesService::readNumber(const core::Variant& value, std::string_view kind, std::string_view key) {
    if (value.getKind() == core::Variant::Kind::Integer) {
        return static_cast<float>(value.getInteger());
    }

    if (value.getKind() == core::Variant::Kind::Number) {
        return static_cast<float>(value.getNumber());
    }

    throw std::invalid_argument(std::format("The \"{}\" of a behavior tree node of the kind \"{}\" is a number.", key, kind));
}

const core::Variant& BehaviorTreesService::readValue(const Blackboard& blackboard, std::string_view key) {
    const core::Variant* value = blackboard.find(key);
    if (value == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The blackboard of the behavior tree holds no value under the key \"{}\".", key));
    }

    return *value;
}

const std::shared_ptr<BehaviorTree>& BehaviorTreesService::find(HaylenHandle tree) {
    const auto found = trees.find(tree);
    if (found == trees.end() || found->second.owner.isEnded()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The behavior tree {} was released or its owner ended.", tree));
    }

    return found->second.tree;
}

BehaviorTreesService::Active& BehaviorTreesService::findActive(std::uint64_t node) {
    const auto found = std::ranges::find(active, node, &Active::node);
    if (found == active.end()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The behavior node {} is not ticking. A node reaches its children and its blackboard only during its tick.", node));
    }

    return *found;
}

} // namespace haylen::ai
