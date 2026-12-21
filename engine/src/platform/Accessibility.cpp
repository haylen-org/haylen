#include "haylen/platform/Accessibility.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/EventBus.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

Accessibility::Accessibility(core::EventBus& bus, AccessibilityClient reader, SystemStateClient state) : events(bus), screenReader(reader), reports(state), revision(state.getRevision()), settings(SystemStateService::fromContract(state.getAccessibilitySettings())), treeWanted(reader.isWanted()) {}

void Accessibility::publish(std::span<const AccessibilityElement> tree, std::uint64_t focusedElement) {
    if (focusedElement == focused && std::ranges::equal(tree, elements)) {
        return;
    }

    elements.assign(tree.begin(), tree.end());
    focused = focusedElement;
    if (screenReader.isPresent()) {
        send();
    }
}

void Accessibility::announce(std::string_view text, bool interrupt) {
    if (text.empty()) {
        throw std::invalid_argument("An announcement needs a text.");
    }

    screenReader.announce(text, interrupt ? AccessibilityClient::Live::Assertive : AccessibilityClient::Live::Polite);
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
    bool changed = false;
    const std::uint64_t reported = reports.getRevision();
    if (reported != revision) {
        revision = reported;
        AccessibilitySettings latest = SystemStateService::fromContract(reports.getAccessibilitySettings());
        changed = latest != settings;
        if (changed) {
            settings = std::move(latest);
            events.emit(AccessibilitySettingsChanged{.settings = settings});
        }
    }

    const bool wanted = screenReader.isWanted();
    const bool wish = wanted != treeWanted;
    treeWanted = wanted;

    const std::scoped_lock lock(mutex);
    return changed || wish || !requests.empty();
}

// Each element goes with its whole box in the content of its parent, which starts where the box of the parent starts less how far the parent scrolled, so a scroll changes the offset of the area that scrolls and none of the elements under it. The screen reader cuts each element to what the ancestors that clip their children show.
// The screen reader receives the whole tree the first time, and then only the elements that changed, in their place among the children of their parent and in the content of their parent, with the ids of the elements that went away.
void Accessibility::send() {
    indices.clear();
    for (std::size_t index = 0; index < elements.size(); ++index) {
        indices.emplace_back(elements[index].id, index);
    }

    std::ranges::sort(indices);
    childCounts.assign(elements.size(), 0);
    std::uint32_t rootCount = 0;

    sent.clear();
    for (const AccessibilityElement& element : elements) {
        const std::optional<std::size_t> parent = findIndex(element.parent);
        math::Vec2 content{};
        if (parent) {
            const AccessibilityElement& around = elements[*parent];
            content = {around.box.x - around.offset.x, around.box.y - around.offset.y};
        }

        const math::Rect2D bounds{element.box.x - content.x, element.box.y - content.y, element.box.width, element.box.height};
        const std::uint32_t order = parent ? childCounts[*parent]++ : rootCount++;
        const AccessibilityElement::TextRuns& text = element.text;
        const AccessibilityClient::Element described{.id = element.id, .parent = element.parent, .order = order, .bounds = bounds, .offset = element.offset, .role = AccessibilityElements::toContract(element.role), .label = element.label, .value = element.value, .hint = element.hint, .states = element.states, .actions = element.actions, .live = static_cast<AccessibilityClient::Live>(element.live), .nativeView = element.nativeView, .graphemes = text.graphemes, .wordStarts = text.wordStarts, .lineStarts = text.lineStarts, .selectionStart = text.selectionStart, .selectionEnd = text.selectionEnd};
        const auto [entry, added] = delivered.try_emplace(element.id);
        Delivered& last = entry->second;
        if (!replacing && !added && isSame(last, described)) {
            continue;
        }

        // The strings take the new text into the room they already hold, so an element that only moves allocates nothing.
        last.parent = element.parent;
        last.order = order;
        last.bounds = bounds;
        last.offset = element.offset;
        last.role = element.role;
        last.label.assign(element.label);
        last.value.assign(element.value);
        last.hint.assign(element.hint);
        last.states = element.states;
        last.actions = element.actions;
        last.live = element.live;
        last.nativeView = element.nativeView;
        last.text = element.text;
        sent.push_back(AccessibilityClient::Element::toC(described));
    }

    removed.clear();
    for (auto entry = delivered.begin(); entry != delivered.end();) {
        if (findIndex(entry->first)) {
            ++entry;
            continue;
        }

        removed.push_back(entry->first);
        entry = delivered.erase(entry);
    }

    const bool replaces = std::exchange(replacing, false);
    screenReader.update({.elements = sent, .removed = replaces ? std::span<const std::uint64_t>{} : std::span<const std::uint64_t>(removed), .replaces = replaces, .focused = focused});
}

// The ids of the elements sorted with their places, which the next tree reuses, so finding a parent allocates nothing.
std::optional<std::size_t> Accessibility::findIndex(std::uint64_t id) const noexcept {
    const auto found = std::ranges::lower_bound(indices, id, {}, &std::pair<std::uint64_t, std::size_t>::first);
    if (found == indices.end() || found->first != id) {
        return std::nullopt;
    }

    return found->second;
}

bool Accessibility::isSame(const Delivered& last, const AccessibilityClient::Element& element) noexcept {
    const bool place = last.parent == element.parent && last.order == element.order && last.bounds == element.bounds && last.offset == element.offset;
    const bool content = AccessibilityElements::toContract(last.role) == element.role && last.label == element.label && last.value == element.value && last.hint == element.hint;
    const AccessibilityElement::TextRuns& text = last.text;
    const bool runs = std::ranges::equal(text.graphemes, element.graphemes) && std::ranges::equal(text.wordStarts, element.wordStarts) && std::ranges::equal(text.lineStarts, element.lineStarts) && text.selectionStart == element.selectionStart && text.selectionEnd == element.selectionEnd;
    return place && content && runs && last.states == element.states && last.actions == element.actions && static_cast<AccessibilityClient::Live>(last.live) == element.live && last.nativeView == element.nativeView;
}

void Accessibility::registerEvents(core::TypeRegistry& types) {
    types.add<AccessibilitySettingsChanged>();
}

} // namespace haylen::platform
