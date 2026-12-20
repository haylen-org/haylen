#include "platform/AccessibilityMirror.hpp"

#include <algorithm>
#include <format>
#include <string_view>

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

void AccessibilityMirror::apply(const AccessibilityClient::Update& update) {
    std::vector<Node> changed;
    changed.reserve(update.elements.size());
    for (const HaylenPlatformAccessibilityElement& value : update.elements) {
        const AccessibilityClient::Element element = AccessibilityClient::Element::fromC(value);
        if (element.id == 0) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, "An element of the tree of accessibility needs an id above 0.");
        }

        changed.push_back(read(element));
    }

    if (update.replaces) {
        nodes.clear();
    }

    for (const std::uint64_t id : update.removed) {
        remove(id);
    }

    for (Node& node : changed) {
        const std::uint64_t id = node.element.id;
        nodes.insert_or_assign(id, std::move(node));
    }

    focused = update.focused;
    resolve();
}

AccessibilityClient::Role AccessibilityMirror::toContract(AccessibilityElement::Role role) noexcept {
    static_assert(listsTheRolesOfTheContract());
    return static_cast<AccessibilityClient::Role>(role);
}

AccessibilityMirror::Node AccessibilityMirror::read(const AccessibilityClient::Element& element) {
    if ((element.states & ~(kStates | kClipsChildren)) != 0U) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no element that hides what lies under it from the reader.");
    }

    if ((element.actions & ~kActions) != 0U) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes only the actions that focus, activate, increment and decrement an element.");
    }

    if (element.live != AccessibilityClient::Live::Off) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no element that tells its changes as a live region. Announce the change instead.");
    }

    if (!element.graphemes.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no text that a reader moves through by character.");
    }

    Node node{.element = {.id = element.id, .parent = element.parent, .bounds = element.bounds, .role = fromContract(element.role), .label = std::string(element.label), .value = std::string(element.value), .hint = std::string(element.hint), .states = static_cast<std::uint8_t>(element.states & kStates), .actions = static_cast<std::uint8_t>(element.actions)}, .order = element.order, .offset = element.offset, .clipsChildren = (element.states & kClipsChildren) != 0U};
    return node;
}

AccessibilityElement::Role AccessibilityMirror::fromContract(AccessibilityClient::Role role) {
    if (static_cast<std::size_t>(role) >= AccessibilityElement::kRoleNames.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The role of an element of the tree of accessibility is none of the roles of the contract.");
    }

    return static_cast<AccessibilityElement::Role>(role);
}

void AccessibilityMirror::remove(std::uint64_t id) {
    std::vector<std::uint64_t> pending{id};
    while (!pending.empty()) {
        const std::uint64_t current = pending.back();
        pending.pop_back();
        nodes.erase(current);
        for (const auto& [child, node] : nodes) {
            if (node.element.parent == current) {
                pending.push_back(child);
            }
        }
    }
}

void AccessibilityMirror::resolve() {
    children.clear();
    for (const auto& [id, node] : nodes) {
        children[node.element.parent].push_back(id);
    }

    for (auto& [parent, ids] : children) {
        // clang-format off
        std::ranges::sort(ids, [this](std::uint64_t left, std::uint64_t right) {
            const std::uint32_t leftOrder = nodes.at(left).order;
            const std::uint32_t rightOrder = nodes.at(right).order;
            return leftOrder != rightOrder ? leftOrder < rightOrder : left < right;
        });
        // clang-format on
    }

    elements.clear();
    place(0, {}, std::nullopt);

    // An element that no walk from the root reaches sits under an element that the tree lacks, or under itself.
    if (elements.size() != nodes.size()) {
        nodes.clear();
        elements.clear();
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An element of the tree of accessibility sits under an element that the tree lacks.");
    }
}

void AccessibilityMirror::place(std::uint64_t parent, math::Vec2 origin, std::optional<math::Rect> clip) {
    const auto found = children.find(parent);
    if (found == children.end()) {
        return;
    }

    for (const std::uint64_t id : found->second) {
        const Node& node = nodes.at(id);
        const math::Rect placed{origin.x + node.element.bounds.x, origin.y + node.element.bounds.y, node.element.bounds.width, node.element.bounds.height};
        const math::Rect shown = clip ? math::Rect::fromMinMax(clip->clamp(placed.getMin()), clip->clamp(placed.getMax())) : placed;

        AccessibilityElement element = node.element;
        element.bounds = shown;
        elements.push_back(std::move(element));

        const math::Vec2 content{placed.x - node.offset.x, placed.y - node.offset.y};
        place(id, content, node.clipsChildren ? std::optional<math::Rect>(shown) : clip);
    }
}

} // namespace haylen::platform
