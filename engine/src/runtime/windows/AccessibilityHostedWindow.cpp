#include "runtime/windows/AccessibilityHostedWindow.hpp"

#include <utility>
#include <vector>

#include "runtime/windows/AccessibilityElement.hpp"
#include "runtime/windows/AccessibilityRoot.hpp"
#include "runtime/windows/AccessibilityTree.hpp"

namespace haylen::platform::windows {

AccessibilityHostedWindow::AccessibilityHostedWindow(std::weak_ptr<AccessibilityTree> owner, std::uint64_t node, HWND hosted) noexcept : tree(std::move(owner)), element(node), window(hosted) {}

IFACEMETHODIMP AccessibilityHostedWindow::QueryInterface(REFIID interfaceId, void** object) {
    if (interfaceId == __uuidof(IUnknown) || interfaceId == __uuidof(IRawElementProviderSimple)) {
        *object = static_cast<IRawElementProviderSimple*>(this);
    } else if (interfaceId == __uuidof(IRawElementProviderFragment)) {
        *object = static_cast<IRawElementProviderFragment*>(this);
    } else {
        *object = nullptr;
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

IFACEMETHODIMP_(ULONG) AccessibilityHostedWindow::AddRef() {
    return ++references;
}

IFACEMETHODIMP_(ULONG) AccessibilityHostedWindow::Release() {
    const ULONG left = --references;
    if (left == 0) {
        delete this;
    }

    return left;
}

// The provider overrides the one that UI Automation keeps for the window. Without that option UI Automation never finds the end of the element, so Narrator and every other client that reads the view waits for an answer that does not come.
IFACEMETHODIMP AccessibilityHostedWindow::get_ProviderOptions(ProviderOptions* options) {
    *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_OverrideProvider | ProviderOptions_UseComThreading);
    return S_OK;
}

IFACEMETHODIMP AccessibilityHostedWindow::GetPatternProvider(PATTERNID, IUnknown** provider) {
    *provider = nullptr;
    return S_OK;
}

// The provider of the window gives every property of the view.
IFACEMETHODIMP AccessibilityHostedWindow::GetPropertyValue(PROPERTYID, VARIANT* value) {
    value->vt = VT_EMPTY;
    return S_OK;
}

IFACEMETHODIMP AccessibilityHostedWindow::get_HostRawElementProvider(IRawElementProviderSimple** provider) {
    return UiaHostProviderFromHwnd(window, provider);
}

// The view is the last child of its node, so it has a sibling only before it, and its own children come from the provider of its window.
IFACEMETHODIMP AccessibilityHostedWindow::Navigate(NavigateDirection direction, IRawElementProviderFragment** found) {
    *found = nullptr;
    const std::shared_ptr<AccessibilityTree> owner = tree.lock();
    if (owner == nullptr || !owner->find(element)) {
        return AccessibilityElement::kElementNotAvailable;
    }

    if (direction == NavigateDirection_Parent) {
        *found = owner->getProvider(element).Detach();
        return S_OK;
    }

    if (direction != NavigateDirection_PreviousSibling) {
        return S_OK;
    }

    const std::vector<std::uint64_t> siblings = owner->getChildren(element);
    if (!siblings.empty()) {
        *found = owner->getProvider(siblings.back()).Detach();
    }

    return S_OK;
}

// UI Automation takes the runtime id of a window from the window itself.
IFACEMETHODIMP AccessibilityHostedWindow::GetRuntimeId(SAFEARRAY** runtimeId) {
    *runtimeId = nullptr;
    return S_OK;
}

IFACEMETHODIMP AccessibilityHostedWindow::get_BoundingRectangle(UiaRect* rectangle) {
    *rectangle = {};
    return S_OK;
}

IFACEMETHODIMP AccessibilityHostedWindow::GetEmbeddedFragmentRoots(SAFEARRAY** roots) {
    *roots = nullptr;
    return S_OK;
}

// The provider of the window moves the focus into it.
IFACEMETHODIMP AccessibilityHostedWindow::SetFocus() {
    return S_OK;
}

IFACEMETHODIMP AccessibilityHostedWindow::get_FragmentRoot(IRawElementProviderFragmentRoot** found) {
    *found = nullptr;
    const std::shared_ptr<AccessibilityTree> owner = tree.lock();
    if (owner == nullptr) {
        return AccessibilityElement::kElementNotAvailable;
    }

    *found = owner->getRoot().Detach();
    return S_OK;
}

} // namespace haylen::platform::windows
