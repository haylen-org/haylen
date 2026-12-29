#include "haylen/ui/accessibility/DrawnElements.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <stdexcept>
#include <utility>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"

namespace haylen::ui {

bool DrawnElements::set(std::vector<Element> value) {
    if (value == elements) {
        return false;
    }

    treeIds = check(value);
    elements = std::move(value);
    return true;
}

// The ids of the tree follow the ids of the app, so an element keeps its place under the cursor of a screen reader while the app describes it again.
void DrawnElements::describe(AccessibilityTree& tree, const Context& context) {
    for (std::size_t index = 0; index < elements.size(); ++index) {
        const Element& element = elements[index];
        described.id = treeIds[index];
        described.parent = element.parent.empty() ? 0 : toTreeId(element.parent);
        described.bounds = element.bounds.translated(origin);
        described.role = element.role;
        described.roleDescription.assign(element.roleDescription);
        described.label.assign(element.label);
        described.value.assign(element.value);
        described.hint.assign(element.hint);
        described.states = element.states;
        described.actions = element.actions;
        tree.addProvided(context, described);
    }
}

bool DrawnElements::perform(std::uint64_t element, platform::AccessibilityElement::Action action) {
    const auto found = std::ranges::find(treeIds, element);
    if (found == treeIds.end()) {
        return false;
    }

    const Element& target = elements[static_cast<std::size_t>(std::distance(treeIds.begin(), found))];
    if ((target.actions & action) == 0U) {
        return false;
    }

    actions.push_back({.element = target.id, .action = action});
    return true;
}

std::optional<DrawnElements::Action> DrawnElements::takeAction() {
    if (actions.empty()) {
        return std::nullopt;
    }

    Action taken = std::move(actions.front());
    actions.erase(actions.begin());
    return taken;
}

std::uint64_t DrawnElements::toTreeId(std::string_view id) noexcept {
    core::Fnv1a<std::uint64_t> hash;
    hash.mix(id);
    return std::max<std::uint64_t>(hash.getValue(), 1U);
}

std::vector<std::uint64_t> DrawnElements::check(const std::vector<Element>& value) {
    std::vector<std::uint64_t> ids;
    ids.reserve(value.size());
    for (const Element& element : value) {
        if (element.id.empty()) {
            throw std::invalid_argument("An element that the app describes for screen readers needs an \"id\".");
        }

        const std::uint64_t id = toTreeId(element.id);
        if (std::ranges::find(ids, id) != ids.end()) {
            throw std::invalid_argument("The elements that the app describes for screen readers hold two elements of the id \"" + element.id + "\". Give every element an id of its own.");
        }

        if (!element.parent.empty() && std::ranges::find(ids, toTreeId(element.parent)) == ids.end()) {
            throw std::invalid_argument("The element \"" + element.id + "\" lies inside the element \"" + element.parent + "\", which no element before it is. Describe a parent before the elements inside it.");
        }

        if ((element.states & ~kStates) != 0U || (element.actions & ~kActions) != 0U) {
            throw std::invalid_argument("The element \"" + element.id + "\" takes the states \"disabled\", \"checked\", \"selected\", \"expanded\" and \"busy\" and the actions \"focus\", \"activate\", \"increment\", \"decrement\" and \"longPress\".");
        }

        ids.push_back(id);
    }

    return ids;
}

} // namespace haylen::ui
