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
    using Role = AccessibilityElement::Role;
    using Contract = AccessibilityClient::Role;
    switch (role) {
    case Role::Group:
        return Contract::Group;
    case Role::Text:
        return Contract::Text;
    case Role::Heading:
        return Contract::Heading;
    case Role::Image:
        return Contract::Image;
    case Role::Button:
        return Contract::Button;
    case Role::CheckBox:
        return Contract::CheckBox;
    case Role::Switch:
        return Contract::Switch;
    case Role::RadioGroup:
        return Contract::RadioGroup;
    case Role::RadioButton:
        return Contract::RadioButton;
    case Role::TabList:
        return Contract::TabList;
    case Role::Tab:
        return Contract::Tab;
    case Role::Slider:
        return Contract::Slider;
    case Role::TextField:
        return Contract::TextField;
    case Role::ComboBox:
        return Contract::ComboBox;
    case Role::ProgressBar:
        return Contract::ProgressBar;
    case Role::List:
        return Contract::List;
    case Role::MenuItem:
        return Contract::MenuItem;
    case Role::Dialog:
        return Contract::Dialog;
    case Role::Alert:
        return Contract::Alert;
    case Role::PlayArea:
        return Contract::PlayArea;
    }

    return Contract::Group;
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
    using Role = AccessibilityElement::Role;
    using Contract = AccessibilityClient::Role;
    switch (role) {
    case Contract::Group:
        return Role::Group;
    case Contract::Text:
        return Role::Text;
    case Contract::Heading:
        return Role::Heading;
    case Contract::Image:
        return Role::Image;
    case Contract::Button:
        return Role::Button;
    case Contract::CheckBox:
        return Role::CheckBox;
    case Contract::Switch:
        return Role::Switch;
    case Contract::RadioGroup:
        return Role::RadioGroup;
    case Contract::RadioButton:
        return Role::RadioButton;
    case Contract::TabList:
        return Role::TabList;
    case Contract::Tab:
        return Role::Tab;
    case Contract::Slider:
        return Role::Slider;
    case Contract::TextField:
        return Role::TextField;
    case Contract::ComboBox:
        return Role::ComboBox;
    case Contract::ProgressBar:
        return Role::ProgressBar;
    case Contract::List:
        return Role::List;
    case Contract::MenuItem:
        return Role::MenuItem;
    case Contract::Dialog:
        return Role::Dialog;
    case Contract::Alert:
        return Role::Alert;
    case Contract::PlayArea:
        return Role::PlayArea;
    case Contract::Menu:
    case Contract::ScrollArea:
    case Contract::Link:
        break;
    }

    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The screen reader of this platform takes no menus, scroll areas or links.");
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
