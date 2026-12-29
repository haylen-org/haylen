#include "runtime/windows/AccessibilityTree.hpp"

#include <oleauto.h>

#include <unordered_set>
#include <utility>

#include "core/WideText.hpp"
#include "runtime/windows/AccessibilityElement.hpp"
#include "runtime/windows/AccessibilityHostedWindow.hpp"
#include "runtime/windows/AccessibilityRoot.hpp"

namespace haylen::platform::windows {

AccessibilityTree::AccessibilityTree(HWND owner, Performer action, std::shared_ptr<const AccessibilityHosts> windows) : window(owner), performer(std::move(action)), hosts(std::move(windows)) {}

AccessibilityTree::~AccessibilityTree() = default;

void AccessibilityTree::update(const std::shared_ptr<const AccessibilityElements>& source, const AccessibilityElements::Changes& changes, math::Vec2 framebuffer) {
    std::vector<Change> found;
    bool focusChanged = false;
    {
        const std::scoped_lock lock(mutex);
        elements = source;
        focusChanged = changes.focused != focused;
        focused = changes.focused;

        // The framebuffer covers the client area of the window, which UI Automation measures in pixels of the screen.
        RECT client{};
        if (window != nullptr && GetClientRect(window, &client) != FALSE && client.right > 0 && framebuffer.x > 0.0F) {
            scale = static_cast<float>(client.right) / framebuffer.x;
        }

        follow(*source, changes, found);
    }

    if (UiaClientsAreListening() == FALSE) {
        return;
    }

    if (changes.structureChanged) {
        UiaRaiseStructureChangedEvent(getRoot().Get(), StructureChangeType_ChildrenInvalidated, nullptr, 0);
    }

    for (const Change& change : found) {
        raise(change);
    }

    if (focusChanged && changes.focused != 0 && source->getFocused() == changes.focused) {
        UiaRaiseAutomationEvent(getProvider(changes.focused).Get(), UIA_AutomationFocusChangedEventId);
    }
}

void AccessibilityTree::announce(std::string_view text, bool interrupt) {
    if (UiaClientsAreListening() == FALSE) {
        return;
    }

    const std::wstring wide = core::WideText::toWide(text);
    BSTR displayString = SysAllocString(wide.c_str());
    BSTR activityId = SysAllocString(L"haylen.announcement");
    UiaRaiseNotificationEvent(getRoot().Get(), NotificationKind_Other, interrupt ? NotificationProcessing_ImportantMostRecent : NotificationProcessing_All, displayString, activityId);
    SysFreeString(activityId);
    SysFreeString(displayString);
}

void AccessibilityTree::perform(const platform::Accessibility::Request& request) const {
    performer(request);
}

Microsoft::WRL::ComPtr<AccessibilityRoot> AccessibilityTree::getRoot() {
    const std::scoped_lock lock(mutex);
    if (!root) {
        root.Attach(new AccessibilityRoot(weak_from_this()));
    }

    return root;
}

Microsoft::WRL::ComPtr<AccessibilityElement> AccessibilityTree::getProvider(std::uint64_t id) {
    const std::scoped_lock lock(mutex);
    Microsoft::WRL::ComPtr<AccessibilityElement>& provider = providers[id];
    if (!provider) {
        provider.Attach(new AccessibilityElement(weak_from_this(), id));
    }

    return provider;
}

Microsoft::WRL::ComPtr<AccessibilityHostedWindow> AccessibilityTree::getHostedProvider(const platform::AccessibilityElement& element) {
    const HWND hosted = element.nativeView != 0 ? hosts->find(element.nativeView) : nullptr;
    if (hosted == nullptr) {
        return nullptr;
    }

    Microsoft::WRL::ComPtr<AccessibilityHostedWindow> provider;
    provider.Attach(new AccessibilityHostedWindow(weak_from_this(), element.id, hosted));
    return provider;
}

// The node of the view is the element whose field names the view, which the tree finds from the top down.
Microsoft::WRL::ComPtr<AccessibilityHostedWindow> AccessibilityTree::findHostedProvider(HWND hosted) {
    const std::uint64_t view = hosts->findView(hosted);
    if (view == 0) {
        return nullptr;
    }

    std::vector<std::uint64_t> pending = getChildren(0);
    while (!pending.empty()) {
        const std::uint64_t id = pending.back();
        pending.pop_back();
        const std::optional<platform::AccessibilityElement> element = find(id);
        if (element && element->nativeView == view) {
            return getHostedProvider(*element);
        }

        const std::vector<std::uint64_t> children = getChildren(id);
        pending.insert(pending.end(), children.begin(), children.end());
    }

    return nullptr;
}

std::optional<platform::AccessibilityElement> AccessibilityTree::find(std::uint64_t id) const {
    const std::shared_ptr<const AccessibilityElements> source = getElements();
    if (source == nullptr) {
        return std::nullopt;
    }

    std::optional<AccessibilityElements::Entry> entry = source->find(id);
    const std::optional<math::Rect2D> shown = source->getScreenBounds(id);
    if (!entry || !shown) {
        return std::nullopt;
    }

    entry->element.bounds = *shown;
    return std::move(entry->element);
}

std::vector<std::uint64_t> AccessibilityTree::getChildren(std::uint64_t parent) const {
    const std::shared_ptr<const AccessibilityElements> source = getElements();
    return source != nullptr ? source->getChildren(parent) : std::vector<std::uint64_t>{};
}

std::optional<std::pair<std::uint32_t, std::uint32_t>> AccessibilityTree::findItemPlace(std::uint64_t id) const {
    const std::shared_ptr<const AccessibilityElements> source = getElements();
    return source != nullptr ? source->findItemPlace(id) : std::nullopt;
}

std::uint64_t AccessibilityTree::getFocused() const {
    const std::shared_ptr<const AccessibilityElements> source = getElements();
    return source != nullptr ? source->getFocused() : 0;
}

// The point of the screen turns into pixels of the framebuffer, where the elements lie.
std::uint64_t AccessibilityTree::findAt(math::Vec2 point) const {
    std::shared_ptr<const AccessibilityElements> source;
    math::Vec2 pixel{};
    {
        const std::scoped_lock lock(mutex);
        source = elements;
        pixel = (point - getOrigin()) / scale;
    }

    return source != nullptr ? source->findAt(pixel) : 0;
}

math::Rect2D AccessibilityTree::toScreen(const math::Rect2D& bounds) const {
    const std::scoped_lock lock(mutex);
    const math::Vec2 origin = getOrigin();
    return {origin.x + bounds.x * scale, origin.y + bounds.y * scale, bounds.width * scale, bounds.height * scale};
}

void AccessibilityTree::disconnect() {
    std::unordered_map<std::uint64_t, Microsoft::WRL::ComPtr<AccessibilityElement>> released;
    {
        const std::scoped_lock lock(mutex);
        released = std::move(providers);
        providers.clear();
        elements.reset();
        told.clear();
    }

    for (const auto& [id, provider] : released) {
        UiaDisconnectProvider(provider.Get());
    }
}

std::shared_ptr<const AccessibilityElements> AccessibilityTree::getElements() const {
    const std::scoped_lock lock(mutex);
    return elements;
}

math::Vec2 AccessibilityTree::getOrigin() const {
    POINT origin{};
    if (window != nullptr) {
        ClientToScreen(window, &origin);
    }

    return {static_cast<float>(origin.x), static_cast<float>(origin.y)};
}

// The provider of an element that left goes, and clients that still hold one hear that it is gone.
void AccessibilityTree::forget(std::uint64_t id) {
    told.erase(id);
    providers.erase(id);
}

// The elements that left go before the changed ones, since an element that an update removes and gives again comes back new. Every other changed element raises the events of what changed since clients last heard of it, and a live element whose label or value came or changed raises the change of its live region, which screen readers say as its live setting asks. The elements take a lock of their own and never call the tree, so the tree reads them while it holds its lock.
void AccessibilityTree::follow(const AccessibilityElements& source, const AccessibilityElements::Changes& changes, std::vector<Change>& found) {
    if (changes.replaces) {
        const std::unordered_set<std::uint64_t> kept(changes.changed.begin(), changes.changed.end());
        std::erase_if(told, [&kept](const auto& entry) { return !kept.contains(entry.first); });
        std::erase_if(providers, [&kept](const auto& entry) { return !kept.contains(entry.first); });
    }

    for (const std::uint64_t id : changes.removed) {
        forget(id);
    }

    for (const std::uint64_t id : changes.changed) {
        platform::AccessibilityElement element = source.find(id).value().element;
        const auto known = told.find(id);
        if (known == told.end()) {
            told.emplace(id, std::move(element));
            continue;
        }

        const std::vector<Change> elementChanges = compare(known->second, element);
        found.insert(found.end(), elementChanges.begin(), elementChanges.end());
        known->second = std::move(element);
    }

    for (const std::uint64_t id : changes.told) {
        found.push_back({.id = id, .event = UIA_LiveRegionChangedEventId});
    }
}

// The name, the value and the states that screen readers follow, each as the property of UI Automation that carries it, and the text and the selection of an element with the text pattern as the events of that pattern.
std::vector<AccessibilityTree::Change> AccessibilityTree::compare(const platform::AccessibilityElement& before, const platform::AccessibilityElement& after) {
    std::vector<Change> changes;
    if (before.label != after.label) {
        changes.push_back({.id = after.id, .property = UIA_NamePropertyId, .before = core::WideText::toWide(before.label), .after = core::WideText::toWide(after.label)});
    }

    if (before.value != after.value && AccessibilityElement::hasPattern(after, UIA_ValuePatternId)) {
        changes.push_back({.id = after.id, .property = UIA_ValueValuePropertyId, .before = core::WideText::toWide(before.value), .after = core::WideText::toWide(after.value)});
    }

    const bool textual = AccessibilityElement::hasPattern(after, UIA_TextPatternId);
    if (before.value != after.value && textual) {
        changes.push_back({.id = after.id, .event = UIA_Text_TextChangedEventId});
    }

    if ((before.text.selectionStart != after.text.selectionStart || before.text.selectionEnd != after.text.selectionEnd) && textual) {
        changes.push_back({.id = after.id, .event = UIA_Text_TextSelectionChangedEventId});
    }

    if (before.value != after.value && AccessibilityElement::hasRange(after)) {
        changes.push_back({.id = after.id, .property = UIA_RangeValueValuePropertyId, .numberBefore = AccessibilityElement::readNumber(before.value), .numberAfter = AccessibilityElement::readNumber(after.value)});
    }

    if (before.has(platform::AccessibilityElement::Checked) != after.has(platform::AccessibilityElement::Checked) && AccessibilityElement::hasPattern(after, UIA_TogglePatternId)) {
        changes.push_back({.id = after.id, .property = UIA_ToggleToggleStatePropertyId, .stateBefore = before.has(platform::AccessibilityElement::Checked) ? ToggleState_On : ToggleState_Off, .stateAfter = after.has(platform::AccessibilityElement::Checked) ? ToggleState_On : ToggleState_Off});
    }

    if (before.scrollPosition != after.scrollPosition && AccessibilityElement::hasPattern(after, UIA_ScrollPatternId)) {
        const bool sideways = after.has(platform::AccessibilityElement::Sideways);
        changes.push_back({.id = after.id, .property = sideways ? UIA_ScrollHorizontalScrollPercentPropertyId : UIA_ScrollVerticalScrollPercentPropertyId, .numberBefore = static_cast<double>(before.scrollPosition) * 100.0, .numberAfter = static_cast<double>(after.scrollPosition) * 100.0});
    }

    const bool selectedBefore = AccessibilityElement::isSelected(before);
    const bool selectedAfter = AccessibilityElement::isSelected(after);
    if (selectedBefore != selectedAfter && AccessibilityElement::hasPattern(after, UIA_SelectionItemPatternId)) {
        changes.push_back({.id = after.id, .property = UIA_SelectionItemIsSelectedPropertyId, .flagBefore = selectedBefore ? TRUE : FALSE, .flagAfter = selectedAfter ? TRUE : FALSE});
        // Screen readers say that an item was picked when it raises the event of its selection, beside the property that changed.
        if (selectedAfter) {
            changes.push_back({.id = after.id, .event = UIA_SelectionItem_ElementSelectedEventId});
        }
    }

    if (before.has(platform::AccessibilityElement::Expanded) != after.has(platform::AccessibilityElement::Expanded) && AccessibilityElement::hasPattern(after, UIA_ExpandCollapsePatternId)) {
        changes.push_back({.id = after.id, .property = UIA_ExpandCollapseExpandCollapseStatePropertyId, .stateBefore = before.has(platform::AccessibilityElement::Expanded) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed, .stateAfter = after.has(platform::AccessibilityElement::Expanded) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed});
    }

    if (before.has(platform::AccessibilityElement::Disabled) != after.has(platform::AccessibilityElement::Disabled)) {
        changes.push_back({.id = after.id, .property = UIA_IsEnabledPropertyId, .flagBefore = before.has(platform::AccessibilityElement::Disabled) ? FALSE : TRUE, .flagAfter = after.has(platform::AccessibilityElement::Disabled) ? FALSE : TRUE});
    }

    return changes;
}

void AccessibilityTree::raise(const Change& change) {
    if (change.event != 0) {
        UiaRaiseAutomationEvent(getProvider(change.id).Get(), change.event);
        return;
    }

    VARIANT before{};
    VARIANT after{};
    if (change.flagBefore) {
        before.vt = VT_BOOL;
        before.boolVal = *change.flagBefore != FALSE ? VARIANT_TRUE : VARIANT_FALSE;
        after.vt = VT_BOOL;
        after.boolVal = *change.flagAfter != FALSE ? VARIANT_TRUE : VARIANT_FALSE;
    } else if (change.stateBefore) {
        before.vt = VT_I4;
        before.lVal = *change.stateBefore;
        after.vt = VT_I4;
        after.lVal = *change.stateAfter;
    } else if (change.numberBefore) {
        before.vt = VT_R8;
        before.dblVal = *change.numberBefore;
        after.vt = VT_R8;
        after.dblVal = *change.numberAfter;
    } else {
        before.vt = VT_BSTR;
        before.bstrVal = SysAllocString(change.before.c_str());
        after.vt = VT_BSTR;
        after.bstrVal = SysAllocString(change.after.c_str());
    }

    UiaRaiseAutomationPropertyChangedEvent(getProvider(change.id).Get(), change.property, before, after);
    VariantClear(&before);
    VariantClear(&after);
}

} // namespace haylen::platform::windows
