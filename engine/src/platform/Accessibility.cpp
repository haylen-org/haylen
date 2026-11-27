#include "haylen/platform/Accessibility.hpp"

#include <algorithm>
#include <stdexcept>

#include "haylen/core/EventBus.hpp"
#include "platform/Host.hpp"

namespace haylen::platform {

Accessibility::Accessibility(Host& owner, core::EventBus& bus) : host(owner), events(bus), settings(owner.getAccessibilitySettings()), treeWanted(owner.isAccessibilityTreeWanted()) {}

void Accessibility::publish(std::span<const AccessibilityElement> tree, std::uint64_t focusedElement) {
    if (focusedElement == focused && std::ranges::equal(tree, elements)) {
        return;
    }

    elements.assign(tree.begin(), tree.end());
    focused = focusedElement;
    host.updateAccessibility(elements, focused);
}

void Accessibility::announce(std::string_view text, bool interrupt) {
    if (text.empty()) {
        throw std::invalid_argument("An announcement needs a text.");
    }

    host.announce(text, interrupt);
}

void Accessibility::perform(const Request& request) {
    const std::scoped_lock lock(mutex);
    requests.push_back(request);
}

void Accessibility::takeRequests(std::vector<Request>& taken) {
    taken.clear();
    const std::scoped_lock lock(mutex);
    taken.swap(requests);
}

bool Accessibility::pump() {
    const AccessibilitySettings reported = host.getAccessibilitySettings();
    const bool changed = reported != settings;
    if (changed) {
        settings = reported;
        events.emit(AccessibilitySettingsChanged{.settings = settings});
    }

    const bool wanted = host.isAccessibilityTreeWanted();
    const bool wish = wanted != treeWanted;
    treeWanted = wanted;

    const std::scoped_lock lock(mutex);
    return changed || wish || !requests.empty();
}

void Accessibility::registerEvents(core::TypeRegistry& types) {
    types.add<AccessibilitySettingsChanged>();
}

} // namespace haylen::platform
