#pragma once

#include <windows.h>

#include <ole2.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <optional>
#include <uiautomation.h>

#include "haylen/platform/Accessibility.hpp"
#include "haylen/platform/AccessibilityElement.hpp"

namespace haylen::platform::windows {

class AccessibilityTree;

// The provider of UI Automation for one element of the tree, with the patterns of its kind: buttons invoke, check boxes and switches toggle, sliders and progress bars give a range value, fields give the text of their value, tabs and radio buttons are selection items, combo boxes expand and collapse, an area whose content goes on past its view scrolls by its pages, an element inside one scrolls into view, and an element whose value has characters serves the text pattern over them. It reads the element from the tree at every call, and an element that left the tree answers that it is no longer available.
class AccessibilityElement final : public IRawElementProviderSimple, public IRawElementProviderFragment, public IInvokeProvider, public IToggleProvider, public IRangeValueProvider, public IValueProvider, public ISelectionItemProvider, public IExpandCollapseProvider, public ITextProvider, public IScrollProvider, public IScrollItemProvider {
  public:
    // The errors of UI Automation, which its header defines as unsigned numbers, while its methods answer them as an `HRESULT`.
    static constexpr HRESULT kElementNotAvailable = static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE);
    static constexpr HRESULT kElementNotEnabled = static_cast<HRESULT>(UIA_E_ELEMENTNOTENABLED);
    static constexpr HRESULT kInvalidOperation = static_cast<HRESULT>(UIA_E_INVALIDOPERATION);

    AccessibilityElement(std::weak_ptr<AccessibilityTree> owner, std::uint64_t element) noexcept;

    AccessibilityElement(const AccessibilityElement&) = delete;
    AccessibilityElement& operator=(const AccessibilityElement&) = delete;

    IFACEMETHODIMP QueryInterface(REFIID interfaceId, void** object) override;
    IFACEMETHODIMP_(ULONG) AddRef() override;
    IFACEMETHODIMP_(ULONG) Release() override;

    [[nodiscard]] std::uint64_t getId() const noexcept {
        return id;
    }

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

    IFACEMETHODIMP Invoke() override;

    IFACEMETHODIMP Toggle() override;
    IFACEMETHODIMP get_ToggleState(ToggleState* state) override;

    IFACEMETHODIMP SetValue(double value) override;
    IFACEMETHODIMP get_Value(double* value) override;
    IFACEMETHODIMP get_IsReadOnly(BOOL* readOnly) override;
    IFACEMETHODIMP get_Maximum(double* value) override;
    IFACEMETHODIMP get_Minimum(double* value) override;
    IFACEMETHODIMP get_LargeChange(double* value) override;
    IFACEMETHODIMP get_SmallChange(double* value) override;

    IFACEMETHODIMP SetValue(LPCWSTR value) override;
    IFACEMETHODIMP get_Value(BSTR* value) override;

    IFACEMETHODIMP Select() override;
    IFACEMETHODIMP AddToSelection() override;
    IFACEMETHODIMP RemoveFromSelection() override;
    IFACEMETHODIMP get_IsSelected(BOOL* selected) override;
    IFACEMETHODIMP get_SelectionContainer(IRawElementProviderSimple** container) override;

    IFACEMETHODIMP Expand() override;
    IFACEMETHODIMP Collapse() override;
    IFACEMETHODIMP get_ExpandCollapseState(ExpandCollapseState* state) override;

    IFACEMETHODIMP GetSelection(SAFEARRAY** ranges) override;
    IFACEMETHODIMP GetVisibleRanges(SAFEARRAY** ranges) override;
    IFACEMETHODIMP RangeFromChild(IRawElementProviderSimple* child, ITextRangeProvider** range) override;
    IFACEMETHODIMP RangeFromPoint(UiaPoint point, ITextRangeProvider** range) override;
    IFACEMETHODIMP get_DocumentRange(ITextRangeProvider** range) override;
    IFACEMETHODIMP get_SupportedTextSelection(SupportedTextSelection* selection) override;

    IFACEMETHODIMP Scroll(ScrollAmount horizontal, ScrollAmount vertical) override;
    IFACEMETHODIMP SetScrollPercent(double horizontal, double vertical) override;
    IFACEMETHODIMP get_HorizontalScrollPercent(double* percent) override;
    IFACEMETHODIMP get_VerticalScrollPercent(double* percent) override;
    IFACEMETHODIMP get_HorizontalViewSize(double* percent) override;
    IFACEMETHODIMP get_VerticalViewSize(double* percent) override;
    IFACEMETHODIMP get_HorizontallyScrollable(BOOL* scrollable) override;
    IFACEMETHODIMP get_VerticallyScrollable(BOOL* scrollable) override;

    IFACEMETHODIMP ScrollIntoView() override;

    // Asks the UI for an action of a screen reader on the element, which an element that is disabled or does not take the action refuses.
    [[nodiscard]] HRESULT perform(platform::Accessibility::Request request) const;

    // The control type of UI Automation for a role, and whether the role takes a pattern.
    [[nodiscard]] static CONTROLTYPEID getControlType(platform::AccessibilityElement::Role role) noexcept;
    [[nodiscard]] static bool hasPattern(const platform::AccessibilityElement& element, PATTERNID pattern) noexcept;
    [[nodiscard]] static bool hasRange(const platform::AccessibilityElement& element) noexcept;

    // Whether a selection item is selected: a radio button is selected while it is checked, the state the UI gives the option a group holds.
    [[nodiscard]] static bool isSelected(const platform::AccessibilityElement& element) noexcept;
    [[nodiscard]] static double readNumber(const std::string& text) noexcept;

  private:
    // How far the content of the element stands along an axis and how much of it shows, in percent, as UI Automation counts them.
    [[nodiscard]] HRESULT getScrollPercent(bool sideways, double* percent) const;
    [[nodiscard]] HRESULT getViewSize(bool sideways, double* percent) const;
    [[nodiscard]] HRESULT getScrollable(bool sideways, BOOL* scrollable) const;

    [[nodiscard]] static LiveSetting getLiveSetting(platform::AccessibilityElement::Live live) noexcept;

    [[nodiscard]] std::shared_ptr<AccessibilityTree> lockTree() const;
    [[nodiscard]] std::optional<platform::AccessibilityElement> read() const;
    [[nodiscard]] HRESULT setText(LPCWSTR value);
    [[nodiscard]] HRESULT getSelection(SAFEARRAY** ranges) const;
    [[nodiscard]] HRESULT getVisibleRanges(SAFEARRAY** ranges) const;
    [[nodiscard]] HRESULT rangeFromChild(IRawElementProviderSimple* child, ITextRangeProvider** range) const;
    [[nodiscard]] HRESULT rangeFromPoint(ITextRangeProvider** range) const;
    [[nodiscard]] HRESULT getDocumentRange(ITextRangeProvider** range) const;
    [[nodiscard]] HRESULT returnFragment(std::uint64_t element, IRawElementProviderFragment** found) const;

    ~AccessibilityElement() = default;

    std::atomic<ULONG> references = 1;
    std::weak_ptr<AccessibilityTree> tree;
    std::uint64_t id;
};

} // namespace haylen::platform::windows
