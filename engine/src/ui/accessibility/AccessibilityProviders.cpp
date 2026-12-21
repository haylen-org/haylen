#include "haylen/ui/accessibility/AccessibilityProviders.hpp"

#include <cstddef>
#include <stdexcept>
#include <utility>

#include "haylen/platform/AccessibilityElement.hpp"
#include "haylen/ui/accessibility/AccessibilityProvider.hpp"
#include "haylen/ui/accessibility/AccessibilityTree.hpp"

namespace haylen::ui {

void AccessibilityProviders::Added::setBlocked(bool) {
    throw std::logic_error("An accessibility provider cannot be blocked. Disconnect it to remove it.");
}

core::Connection AccessibilityProviders::add(std::string label, std::shared_ptr<AccessibilityProvider> provider, core::Lifetime lifetime) {
    if (provider == nullptr) {
        throw std::invalid_argument("An accessibility provider needs the object that describes its elements.");
    }

    if (label.empty()) {
        throw std::invalid_argument("An accessibility provider needs a label, which screen readers read for the group of its elements.");
    }

    auto added = std::make_shared<Added>();
    added->owner = std::move(lifetime);
    entries.push_back({.label = std::move(label), .provider = std::move(provider), .added = added, .id = next++});
    return core::Connection(added);
}

void AccessibilityProviders::describe(AccessibilityTree& tree, const Context& context, const math::Rect2D& display) {
    std::erase_if(entries, [](const Entry& entry) { return !entry.added->isConnected(); });

    // A provider may add providers while it describes, so the loop reaches only the entries that were there before it, and the tree reads the label of the graft point before the provider describes.
    const std::size_t count = entries.size();
    for (std::size_t index = 0; index < count && index < entries.size(); ++index) {
        const Entry& entry = entries[index];
        if (entry.added->isConnected()) {
            const std::shared_ptr<AccessibilityProvider> provider = entry.provider;
            tree.graft(context, provider, entry.id, display, platform::AccessibilityElement::Role::Group, entry.label);
        }
    }
}

} // namespace haylen::ui
