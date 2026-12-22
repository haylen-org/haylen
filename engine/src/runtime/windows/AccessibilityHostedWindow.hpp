#pragma once

#include <windows.h>

#include <ole2.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <uiautomation.h>

namespace haylen::platform::windows {

class AccessibilityTree;

// The provider of UI Automation for the child window of a native view, the last child of the element of its node. The provider that UI Automation keeps for the window gives its name, its place and its own elements, so Narrator reads the view inside its node, in the order of the GUI, instead of as a sibling of the elements of the window of the app.
class AccessibilityHostedWindow final : public IRawElementProviderSimple, public IRawElementProviderFragment {
  public:
    AccessibilityHostedWindow(std::weak_ptr<AccessibilityTree> owner, std::uint64_t node, HWND hosted) noexcept;

    AccessibilityHostedWindow(const AccessibilityHostedWindow&) = delete;
    AccessibilityHostedWindow& operator=(const AccessibilityHostedWindow&) = delete;

    IFACEMETHODIMP QueryInterface(REFIID interfaceId, void** object) override;
    IFACEMETHODIMP_(ULONG) AddRef() override;
    IFACEMETHODIMP_(ULONG) Release() override;

    IFACEMETHODIMP get_ProviderOptions(ProviderOptions* options) override;
    IFACEMETHODIMP GetPatternProvider(PATTERNID pattern, IUnknown** provider) override;
    IFACEMETHODIMP GetPropertyValue(PROPERTYID property, VARIANT* value) override;
    IFACEMETHODIMP get_HostRawElementProvider(IRawElementProviderSimple** provider) override;

    IFACEMETHODIMP Navigate(NavigateDirection direction, IRawElementProviderFragment** found) override;
    IFACEMETHODIMP GetRuntimeId(SAFEARRAY** runtimeId) override;
    IFACEMETHODIMP get_BoundingRectangle(UiaRect* rectangle) override;
    IFACEMETHODIMP GetEmbeddedFragmentRoots(SAFEARRAY** roots) override;
    IFACEMETHODIMP SetFocus() override;
    IFACEMETHODIMP get_FragmentRoot(IRawElementProviderFragmentRoot** found) override;

  private:
    ~AccessibilityHostedWindow() = default;

    std::atomic<ULONG> references = 1;
    std::weak_ptr<AccessibilityTree> tree;
    std::uint64_t element;
    HWND window;
};

} // namespace haylen::platform::windows
