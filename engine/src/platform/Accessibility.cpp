#include "haylen/platform/Accessibility.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "haylen/core/EventBus.hpp"
#include "platform/AccessibilityElements.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

Accessibility::Accessibility(core::EventBus& bus, AccessibilityClient reader, SystemStateClient state, bool outputMirror) : events(bus), screenReader(reader), reports(state), revision(state.getRevision()), settings(SystemStateService::fromContract(state.getAccessibilitySettings())), treeWanted(reader.isWanted(0)), mirrorEnabled(outputMirror) {
    sendMirror();
}

void Accessibility::publish(std::span<const AccessibilityElement> tree, std::uint64_t focusedElement) {
    take(window, tree, focusedElement);
}

bool Accessibility::isOutputTreeWanted(std::uint32_t output) noexcept {
    return treeEnabled || (screenReader.isPresent() && screenReader.isWanted(output));
}

void Accessibility::publishOutput(std::uint32_t output, std::span<const AccessibilityElement> tree, std::uint64_t focusedElement) {
    Tree* found = findOutput(output);
    if (found == nullptr) {
        outputs.push_back(std::make_unique<Tree>());
        found = outputs.back().get();
        found->output = output;
    }

    take(*found, tree, focusedElement);
}

// An output whose GUIs went away hands the screen reader an empty tree, so its window holds no elements that nothing answers.
void Accessibility::endOutput(std::uint32_t output) {
    Tree* found = findOutput(output);
    if (found == nullptr) {
        return;
    }

    if (screenReader.isPresent() && !found->delivered.empty()) {
        screenReader.update({.output = output, .replaces = true});
    }

    std::erase_if(outputs, [found](const std::unique_ptr<Tree>& tree) { return tree.get() == found; });
}

// The trees of the outputs go to the screen reader whole once the mirror turns on or off, and the frame that follows builds them as the screen reader now wants them.
void Accessibility::setOutputMirrorEnabled(bool value) {
    if (value == mirrorEnabled) {
        return;
    }

    mirrorEnabled = value;
    mirrorChanged = true;
    for (const std::unique_ptr<Tree>& tree : outputs) {
        tree->elements.clear();
        tree->delivered.clear();
        tree->replacing = true;
    }

    sendMirror();
}

void Accessibility::setOutputMirrorLabel(std::string_view value) {
    if (value == mirrorLabel) {
        return;
    }

    mirrorLabel.assign(value);
    sendMirror();
}

void Accessibility::sendMirror() {
    if (screenReader.isPresent()) {
        screenReader.setOutputMirror({.enabled = mirrorEnabled, .label = mirrorLabel});
    }
}

std::span<const AccessibilityElement> Accessibility::getOutputElements(std::uint32_t output) const noexcept {
    const Tree* found = findOutput(output);
    return found != nullptr ? std::span<const AccessibilityElement>(found->elements) : std::span<const AccessibilityElement>{};
}

void Accessibility::take(Tree& tree, std::span<const AccessibilityElement> elements, std::uint64_t focusedElement) {
    if (focusedElement == tree.focused && std::ranges::equal(elements, tree.elements)) {
        return;
    }

    tree.elements.assign(elements.begin(), elements.end());
    tree.focused = focusedElement;
    if (screenReader.isPresent()) {
        send(tree);
    }
}

Accessibility::Tree* Accessibility::findOutput(std::uint32_t output) const noexcept {
    const auto found = std::ranges::find(outputs, output, [](const std::unique_ptr<Tree>& tree) { return tree->output; });
    return found != outputs.end() ? found->get() : nullptr;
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

    const bool wanted = screenReader.isWanted(0);
    const bool wish = wanted != treeWanted || std::exchange(mirrorChanged, false);
    treeWanted = wanted;

    const std::scoped_lock lock(mutex);
    return changed || wish || !requests.empty();
}

// Each element goes with its whole box in the content of its parent, which starts where the box of the parent starts less how far the parent scrolled, so a scroll changes the offset of the area that scrolls and none of the elements under it. The screen reader cuts each element to what the ancestors that clip their children show.
// The screen reader receives the whole tree the first time, and then only the elements that changed, in their place among the children of their parent and in the content of their parent, with the ids of the elements that went away.
void Accessibility::send(Tree& tree) {
    tree.indices.clear();
    for (std::size_t index = 0; index < tree.elements.size(); ++index) {
        tree.indices.emplace_back(tree.elements[index].id, index);
    }

    std::ranges::sort(tree.indices);
    tree.childCounts.assign(tree.elements.size(), 0);
    std::uint32_t rootCount = 0;

    tree.sent.clear();
    for (const AccessibilityElement& element : tree.elements) {
        const std::optional<std::size_t> parent = findIndex(tree, element.parent);
        math::Vec2 content{};
        if (parent) {
            const AccessibilityElement& around = tree.elements[*parent];
            content = {around.box.x - around.offset.x, around.box.y - around.offset.y};
        }

        const math::Rect2D bounds{element.box.x - content.x, element.box.y - content.y, element.box.width, element.box.height};
        const std::uint32_t order = parent ? tree.childCounts[*parent]++ : rootCount++;
        const AccessibilityElement::TextRuns& text = element.text;
        const AccessibilityClient::Element described{.id = element.id, .parent = element.parent, .order = order, .bounds = bounds, .offset = element.offset, .role = AccessibilityElements::toContract(element.role), .roleDescription = element.roleDescription, .label = element.label, .value = element.value, .hint = element.hint, .longPressName = element.longPressName, .states = element.states, .actions = element.actions, .live = static_cast<AccessibilityClient::Live>(element.live), .nativeView = element.nativeView, .graphemes = text.graphemes, .wordStarts = text.wordStarts, .lineStarts = text.lineStarts, .selectionStart = text.selectionStart, .selectionEnd = text.selectionEnd, .itemCount = element.itemCount, .itemPlace = element.itemPlace, .itemsShown = element.itemsShown, .scrollPosition = element.scrollPosition, .scrollShown = element.scrollShown};
        const auto [entry, added] = tree.delivered.try_emplace(element.id);
        Delivered& last = entry->second;
        if (!tree.replacing && !added && isSame(last, described)) {
            continue;
        }

        // The strings take the new text into the room they already hold, so an element that only moves allocates nothing.
        last.parent = element.parent;
        last.order = order;
        last.bounds = bounds;
        last.offset = element.offset;
        last.role = element.role;
        last.roleDescription.assign(element.roleDescription);
        last.label.assign(element.label);
        last.value.assign(element.value);
        last.hint.assign(element.hint);
        last.longPressName.assign(element.longPressName);
        last.states = element.states;
        last.actions = element.actions;
        last.live = element.live;
        last.nativeView = element.nativeView;
        last.text = element.text;
        last.itemCount = element.itemCount;
        last.itemPlace = element.itemPlace;
        last.itemsShown.assign(element.itemsShown);
        last.scrollPosition = element.scrollPosition;
        last.scrollShown = element.scrollShown;
        tree.sent.push_back(AccessibilityClient::Element::toC(described));
    }

    tree.removed.clear();
    for (auto entry = tree.delivered.begin(); entry != tree.delivered.end();) {
        if (findIndex(tree, entry->first)) {
            ++entry;
            continue;
        }

        tree.removed.push_back(entry->first);
        entry = tree.delivered.erase(entry);
    }

    const bool replaces = std::exchange(tree.replacing, false);
    screenReader.update({.output = tree.output, .elements = tree.sent, .removed = replaces ? std::span<const std::uint64_t>{} : std::span<const std::uint64_t>(tree.removed), .replaces = replaces, .focused = tree.focused});
}

// The ids of the elements sorted with their places, which the next tree reuses, so finding a parent allocates nothing.
std::optional<std::size_t> Accessibility::findIndex(const Tree& tree, std::uint64_t id) noexcept {
    const auto found = std::ranges::lower_bound(tree.indices, id, {}, &std::pair<std::uint64_t, std::size_t>::first);
    if (found == tree.indices.end() || found->first != id) {
        return std::nullopt;
    }

    return found->second;
}

bool Accessibility::isSame(const Delivered& last, const AccessibilityClient::Element& element) noexcept {
    const bool place = last.parent == element.parent && last.order == element.order && last.bounds == element.bounds && last.offset == element.offset;
    const bool content = AccessibilityElements::toContract(last.role) == element.role && last.roleDescription == element.roleDescription && last.label == element.label && last.value == element.value && last.hint == element.hint && last.longPressName == element.longPressName;
    const AccessibilityElement::TextRuns& text = last.text;
    const bool runs = std::ranges::equal(text.graphemes, element.graphemes) && std::ranges::equal(text.wordStarts, element.wordStarts) && std::ranges::equal(text.lineStarts, element.lineStarts) && text.selectionStart == element.selectionStart && text.selectionEnd == element.selectionEnd;
    const bool items = last.itemCount == element.itemCount && last.itemPlace == element.itemPlace && last.itemsShown == element.itemsShown;
    const bool scroll = last.scrollPosition == element.scrollPosition && last.scrollShown == element.scrollShown;
    return place && content && runs && items && scroll && last.states == element.states && last.actions == element.actions && static_cast<AccessibilityClient::Live>(last.live) == element.live && last.nativeView == element.nativeView;
}

void Accessibility::addEvents(core::TypeRegistry& types) {
    types.add<AccessibilitySettingsChanged>();
}

} // namespace haylen::platform
