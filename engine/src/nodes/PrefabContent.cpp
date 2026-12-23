#include "haylen/nodes/PrefabContent.hpp"

#include <algorithm>
#include <utility>

namespace haylen::nodes {

std::shared_ptr<const PrefabContent> PrefabContent::create(Settings settings) {
    return std::make_shared<const PrefabContent>(std::move(settings), Passkey{});
}

PrefabContent::PrefabContent(Settings settings, Passkey) noexcept : values(std::move(settings)) {
    own(values.root, 1);
}

void PrefabContent::own(PrefabNode& node, int level) noexcept {
    node.owner = this;
    ++nodeCount;
    depth = std::max(depth, level);
    for (PrefabNode& child : node.children) {
        own(child, level + 1);
    }
}

bool PrefabContent::isCurrent() const noexcept {
    return !retired && std::ranges::all_of(values.uses, [](const Use& use) { return use.content->isCurrent(); });
}

PrefabNode PrefabContent::copy(const std::shared_ptr<const PrefabContent>& content) {
    PrefabNode root = copyNode(content, content->getRoot());
    if (content->getBuild()) {
        root.builder = content;
    }

    return root;
}

// The counterpart shares the ownership of the content, so a node that came from it keeps the whole tree.
PrefabNode PrefabContent::copyNode(const std::shared_ptr<const PrefabContent>& content, const PrefabNode& node) {
    PrefabNode copied{.keys = node.keys, .source = std::shared_ptr<const PrefabNode>(content, &node), .builder = node.builder};
    copied.children.reserve(node.children.size());
    for (const PrefabNode& child : node.children) {
        copied.children.push_back(copyNode(content, child));
    }

    return copied;
}

const PrefabContent* PrefabContent::findInstanced(const PrefabNode* origin) noexcept {
    for (const PrefabNode* node = origin; node != nullptr; node = node->source.get()) {
        const PrefabContent* content = node->owner;
        if (content != nullptr && &content->getRoot() == node && !content->getPath().empty()) {
            return content;
        }
    }

    return nullptr;
}

const PrefabNode* PrefabContent::findCounterpart(const PrefabNode* origin) const noexcept {
    const PrefabNode* node = origin;
    while (node != nullptr && node->owner != this) {
        node = node->source.get();
    }

    return node;
}

} // namespace haylen::nodes
