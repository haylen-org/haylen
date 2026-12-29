#include "ui/ContractAccessibility.hpp"

#include <bit>
#include <format>

#include "haylen/core/ContractError.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"

namespace haylen::ui {

void ContractAccessibility::describe(AccessibilityTree& tree, const Context& context) {
    Elements elements(tree, context, element);
    client.describe(elements.getClient());
}

// An action of the engine is one bit, whose place is the value of the action of the contract.
bool ContractAccessibility::perform(std::uint64_t id, platform::AccessibilityElement::Action action) {
    const auto contractAction = static_cast<platform::AccessibilityClient::Action>(std::countr_zero(static_cast<unsigned>(action)));
    return client.perform(id, contractAction);
}

void ContractAccessibility::Elements::add(const platform::AccessibilityClient::Element& described) {
    if (described.id == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "An element of an accessibility provider needs an id that is not 0.");
    }

    read(described, element);
    tree.addProvided(context, element);
}

// The roles, the states and the actions of the contract keep the values and the bits of those of the engine, so they cross as they are.
void ContractAccessibility::read(const platform::AccessibilityClient::Element& described, platform::AccessibilityElement& element) {
    const bool knownRole = described.role <= platform::AccessibilityClient::Role::PlayArea;
    const bool knownLive = described.live <= platform::AccessibilityClient::Live::Assertive;
    if (!knownRole || !knownLive) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The element {} of a plugin needs a role that screen readers know and a live setting of off, polite or assertive.", described.id));
    }

    element.id = described.id;
    element.parent = described.parent;
    element.bounds = described.bounds;
    element.box = described.bounds;
    element.offset = described.offset;
    element.role = static_cast<platform::AccessibilityElement::Role>(described.role);
    element.roleDescription.assign(described.roleDescription);
    element.label.assign(described.label);
    element.value.assign(described.value);
    element.hint.assign(described.hint);
    element.states = static_cast<std::uint16_t>(described.states);
    element.actions = static_cast<std::uint16_t>(described.actions);
    element.live = static_cast<platform::AccessibilityElement::Live>(described.live);
    element.nativeView = described.nativeView;
    element.text.graphemes.assign(described.graphemes.begin(), described.graphemes.end());
    element.text.wordStarts.assign(described.wordStarts.begin(), described.wordStarts.end());
    element.text.lineStarts.assign(described.lineStarts.begin(), described.lineStarts.end());
    element.text.selectionStart = described.selectionStart;
    element.text.selectionEnd = described.selectionEnd;
    element.itemCount = described.itemCount;
    element.itemPlace = described.itemPlace;
    element.itemsShown.assign(described.itemsShown);
    element.scrollPosition = described.scrollPosition;
    element.scrollShown = described.scrollShown;
}

} // namespace haylen::ui
