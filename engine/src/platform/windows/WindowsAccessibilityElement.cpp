#include "platform/windows/WindowsAccessibilityElement.hpp"

#include <oleauto.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cwchar>
#include <string>
#include <vector>

#include "core/WideText.hpp"
#include "platform/BoundaryGuard.hpp"
#include "platform/windows/WindowsAccessibilityRoot.hpp"
#include "platform/windows/WindowsAccessibilityTextRange.hpp"
#include "platform/windows/WindowsAccessibilityTree.hpp"

namespace haylen::platform {

WindowsAccessibilityElement::WindowsAccessibilityElement(std::weak_ptr<WindowsAccessibilityTree> owner, std::uint64_t element) noexcept : tree(std::move(owner)), id(element) {}

IFACEMETHODIMP WindowsAccessibilityElement::QueryInterface(REFIID interfaceId, void** object) {
    if (interfaceId == __uuidof(IUnknown) || interfaceId == __uuidof(IRawElementProviderSimple)) {
        *object = static_cast<IRawElementProviderSimple*>(this);
    } else if (interfaceId == __uuidof(IRawElementProviderFragment)) {
        *object = static_cast<IRawElementProviderFragment*>(this);
    } else if (interfaceId == __uuidof(IInvokeProvider)) {
        *object = static_cast<IInvokeProvider*>(this);
    } else if (interfaceId == __uuidof(IToggleProvider)) {
        *object = static_cast<IToggleProvider*>(this);
    } else if (interfaceId == __uuidof(IRangeValueProvider)) {
        *object = static_cast<IRangeValueProvider*>(this);
    } else if (interfaceId == __uuidof(IValueProvider)) {
        *object = static_cast<IValueProvider*>(this);
    } else if (interfaceId == __uuidof(ISelectionItemProvider)) {
        *object = static_cast<ISelectionItemProvider*>(this);
    } else if (interfaceId == __uuidof(IExpandCollapseProvider)) {
        *object = static_cast<IExpandCollapseProvider*>(this);
    } else if (interfaceId == __uuidof(ITextProvider)) {
        *object = static_cast<ITextProvider*>(this);
    } else {
        *object = nullptr;
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

IFACEMETHODIMP_(ULONG) WindowsAccessibilityElement::AddRef() {
    return ++references;
}

IFACEMETHODIMP_(ULONG) WindowsAccessibilityElement::Release() {
    const ULONG left = --references;
    if (left == 0) {
        delete this;
    }

    return left;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_ProviderOptions(ProviderOptions* options) {
    *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::GetPatternProvider(PATTERNID pattern, IUnknown** provider) {
    *provider = nullptr;
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    if (hasPattern(*element, pattern)) {
        *provider = static_cast<IRawElementProviderSimple*>(this);
        AddRef();
    }

    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::GetPropertyValue(PROPERTYID property, VARIANT* value) {
    value->vt = VT_EMPTY;
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    // clang-format off
    const auto text = [value](const std::string& source) {
        value->vt = VT_BSTR;
        value->bstrVal = SysAllocString(core::WideText::toWide(source).c_str());
    };
    const auto flag = [value](bool on) {
        value->vt = VT_BOOL;
        value->boolVal = on ? VARIANT_TRUE : VARIANT_FALSE;
    };
    // clang-format on
    switch (property) {
    case UIA_NamePropertyId:
        text(element->label);
        break;
    case UIA_HelpTextPropertyId:
        text(element->hint);
        break;
    case UIA_AutomationIdPropertyId:
        text(std::to_string(element->id));
        break;
    case UIA_FrameworkIdPropertyId:
        value->vt = VT_BSTR;
        value->bstrVal = SysAllocString(L"Haylen");
        break;
    case UIA_ControlTypePropertyId:
        value->vt = VT_I4;
        value->lVal = getControlType(element->role);
        break;
    case UIA_IsEnabledPropertyId:
        flag(!element->has(AccessibilityElement::Disabled));
        break;
    case UIA_IsKeyboardFocusablePropertyId:
        flag(element->can(AccessibilityElement::Focus));
        break;
    case UIA_HasKeyboardFocusPropertyId: {
        const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
        flag(owner != nullptr && owner->getFocused() == id);
        break;
    }
    case UIA_IsControlElementPropertyId:
    case UIA_IsContentElementPropertyId:
        flag(true);
        break;
    case UIA_IsDialogPropertyId:
        flag(element->role == AccessibilityElement::Role::Dialog);
        break;
    case UIA_HeadingLevelPropertyId:
        value->vt = VT_I4;
        value->lVal = element->role == AccessibilityElement::Role::Heading ? HeadingLevel1 : HeadingLevel_None;
        break;
    case UIA_LiveSettingPropertyId:
        value->vt = VT_I4;
        value->lVal = getLiveSetting(element->live);
        break;
    case UIA_ItemStatusPropertyId:
        if (element->has(AccessibilityElement::Busy)) {
            value->vt = VT_BSTR;
            value->bstrVal = SysAllocString(L"Busy");
        }

        break;
    default:
        break;
    }

    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_HostRawElementProvider(IRawElementProviderSimple** provider) {
    *provider = nullptr;
    return S_OK;
}

// The parent of an element at the top is the root, and the siblings of an element are the children of its parent in their order.
IFACEMETHODIMP WindowsAccessibilityElement::Navigate(NavigateDirection direction, IRawElementProviderFragment** found) {
    *found = nullptr;
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    const std::optional<AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return kElementNotAvailable;
    }

    switch (direction) {
    case NavigateDirection_Parent:
        if (element->parent == 0 || !owner->find(element->parent)) {
            *found = owner->getRoot().Detach();
            return S_OK;
        }

        return returnFragment(element->parent, found);
    case NavigateDirection_FirstChild:
    case NavigateDirection_LastChild: {
        const std::vector<std::uint64_t> descendants = owner->getChildren(id);
        if (descendants.empty()) {
            return S_OK;
        }

        return returnFragment(direction == NavigateDirection_FirstChild ? descendants.front() : descendants.back(), found);
    }
    case NavigateDirection_NextSibling:
    case NavigateDirection_PreviousSibling: {
        const std::vector<std::uint64_t> siblings = owner->getChildren(owner->find(element->parent) ? element->parent : 0);
        const auto position = std::ranges::find(siblings, id);
        if (position == siblings.end()) {
            return S_OK;
        }

        if (direction == NavigateDirection_NextSibling) {
            return position + 1 != siblings.end() ? returnFragment(*(position + 1), found) : S_OK;
        }

        return position != siblings.begin() ? returnFragment(*(position - 1), found) : S_OK;
    }
    }

    return S_OK;
}

// The runtime id joins the mark of a fragment with the id of the element in two halves of 32 bits.
IFACEMETHODIMP WindowsAccessibilityElement::GetRuntimeId(SAFEARRAY** runtimeId) {
    *runtimeId = nullptr;
    const std::array<int, 3> parts{UiaAppendRuntimeId, static_cast<int>(id & 0xFFFFFFFFU), static_cast<int>(id >> 32U)};
    SAFEARRAY* array = SafeArrayCreateVector(VT_I4, 0, static_cast<ULONG>(parts.size()));
    if (array == nullptr) {
        return E_OUTOFMEMORY;
    }

    for (LONG index = 0; index < static_cast<LONG>(parts.size()); ++index) {
        int part = parts[static_cast<std::size_t>(index)];
        SafeArrayPutElement(array, &index, &part);
    }

    *runtimeId = array;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_BoundingRectangle(UiaRect* rectangle) {
    *rectangle = {};
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    const std::optional<AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return kElementNotAvailable;
    }

    const math::Rect2D screen = owner->toScreen(element->bounds);
    *rectangle = {.left = screen.x, .top = screen.y, .width = screen.width, .height = screen.height};
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::GetEmbeddedFragmentRoots(SAFEARRAY** roots) {
    *roots = nullptr;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::SetFocus() {
    return perform({.action = AccessibilityElement::Focus});
}

IFACEMETHODIMP WindowsAccessibilityElement::get_FragmentRoot(IRawElementProviderFragmentRoot** found) {
    *found = nullptr;
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    if (owner == nullptr) {
        return kElementNotAvailable;
    }

    *found = owner->getRoot().Detach();
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::Invoke() {
    return perform({.action = AccessibilityElement::Activate});
}

IFACEMETHODIMP WindowsAccessibilityElement::Toggle() {
    return perform({.action = AccessibilityElement::Activate});
}

IFACEMETHODIMP WindowsAccessibilityElement::get_ToggleState(ToggleState* state) {
    const std::optional<AccessibilityElement> element = read();
    *state = element && element->has(AccessibilityElement::Checked) ? ToggleState_On : ToggleState_Off;
    return element ? S_OK : kElementNotAvailable;
}

// The engine knows the number of a value and not its range, so a new value moves the control one step toward it.
IFACEMETHODIMP WindowsAccessibilityElement::SetValue(double value) {
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const double current = readNumber(element->value);
    if (value > current) {
        return perform({.action = AccessibilityElement::Increment});
    }

    if (value < current) {
        return perform({.action = AccessibilityElement::Decrement});
    }

    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_Value(double* value) {
    const std::optional<AccessibilityElement> element = read();
    *value = element ? readNumber(element->value) : 0.0;
    return element ? S_OK : kElementNotAvailable;
}

// A range moves while the control takes steps, and an element whose text a screen reader replaces takes a new value.
IFACEMETHODIMP WindowsAccessibilityElement::get_IsReadOnly(BOOL* readOnly) {
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        *readOnly = TRUE;
        return kElementNotAvailable;
    }

    const bool steps = hasRange(*element) && element->can(AccessibilityElement::Increment);
    const bool editable = element->can(AccessibilityElement::ReplaceText) && !element->has(AccessibilityElement::Disabled);
    *readOnly = steps || editable ? FALSE : TRUE;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_Maximum(double* value) {
    return get_Value(value);
}

IFACEMETHODIMP WindowsAccessibilityElement::get_Minimum(double* value) {
    return get_Value(value);
}

IFACEMETHODIMP WindowsAccessibilityElement::get_LargeChange(double* value) {
    *value = 0.0;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_SmallChange(double* value) {
    *value = 0.0;
    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::SetValue(LPCWSTR value) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return setText(value); });
}

IFACEMETHODIMP WindowsAccessibilityElement::get_Value(BSTR* value) {
    const std::optional<AccessibilityElement> element = read();
    *value = SysAllocString(element ? core::WideText::toWide(element->value).c_str() : L"");
    return element ? S_OK : kElementNotAvailable;
}

IFACEMETHODIMP WindowsAccessibilityElement::Select() {
    return perform({.action = AccessibilityElement::Activate});
}

IFACEMETHODIMP WindowsAccessibilityElement::AddToSelection() {
    return perform({.action = AccessibilityElement::Activate});
}

IFACEMETHODIMP WindowsAccessibilityElement::RemoveFromSelection() {
    return kInvalidOperation;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_IsSelected(BOOL* selected) {
    const std::optional<AccessibilityElement> element = read();
    *selected = element && isSelected(*element) ? TRUE : FALSE;
    return element ? S_OK : kElementNotAvailable;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_SelectionContainer(IRawElementProviderSimple** container) {
    *container = nullptr;
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    const std::optional<AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (element && owner->find(element->parent)) {
        *container = owner->getProvider(element->parent).Detach();
    }

    return S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::Expand() {
    const std::optional<AccessibilityElement> element = read();
    return element && !element->has(AccessibilityElement::Expanded) ? perform({.action = AccessibilityElement::Activate}) : S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::Collapse() {
    const std::optional<AccessibilityElement> element = read();
    return element && element->has(AccessibilityElement::Expanded) ? perform({.action = AccessibilityElement::Activate}) : S_OK;
}

IFACEMETHODIMP WindowsAccessibilityElement::get_ExpandCollapseState(ExpandCollapseState* state) {
    const std::optional<AccessibilityElement> element = read();
    *state = element && element->has(AccessibilityElement::Expanded) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed;
    return element ? S_OK : kElementNotAvailable;
}

IFACEMETHODIMP WindowsAccessibilityElement::GetSelection(SAFEARRAY** ranges) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getSelection(ranges); });
}

IFACEMETHODIMP WindowsAccessibilityElement::GetVisibleRanges(SAFEARRAY** ranges) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getVisibleRanges(ranges); });
}

IFACEMETHODIMP WindowsAccessibilityElement::RangeFromChild(IRawElementProviderSimple* child, ITextRangeProvider** range) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return rangeFromChild(child, range); });
}

// The engine knows where the element lies and not where each of its characters lies, so every point falls at the start of its text.
IFACEMETHODIMP WindowsAccessibilityElement::RangeFromPoint(UiaPoint, ITextRangeProvider** range) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return rangeFromPoint(range); });
}

IFACEMETHODIMP WindowsAccessibilityElement::get_DocumentRange(ITextRangeProvider** range) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getDocumentRange(range); });
}

// A text of the engine has one selection, which is its caret when it selects nothing.
IFACEMETHODIMP WindowsAccessibilityElement::get_SupportedTextSelection(SupportedTextSelection* selection) {
    *selection = SupportedTextSelection_Single;
    return S_OK;
}

HRESULT WindowsAccessibilityElement::perform(Accessibility::Request request) const {
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    const std::optional<AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return kElementNotAvailable;
    }

    if (element->has(AccessibilityElement::Disabled)) {
        return kElementNotEnabled;
    }

    if (!element->can(request.action)) {
        return kInvalidOperation;
    }

    request.element = id;
    owner->perform(request);
    return S_OK;
}

CONTROLTYPEID WindowsAccessibilityElement::getControlType(AccessibilityElement::Role role) noexcept {
    using Role = AccessibilityElement::Role;
    switch (role) {
    case Role::Group:
    case Role::RadioGroup:
        return UIA_GroupControlTypeId;
    case Role::Text:
    case Role::Heading:
    case Role::Alert:
        return UIA_TextControlTypeId;
    case Role::Image:
        return UIA_ImageControlTypeId;
    case Role::Button:
    case Role::Switch:
        return UIA_ButtonControlTypeId;
    case Role::CheckBox:
        return UIA_CheckBoxControlTypeId;
    case Role::RadioButton:
        return UIA_RadioButtonControlTypeId;
    case Role::TabList:
        return UIA_TabControlTypeId;
    case Role::Tab:
        return UIA_TabItemControlTypeId;
    case Role::Slider:
        return UIA_SliderControlTypeId;
    case Role::TextField:
        return UIA_EditControlTypeId;
    case Role::ComboBox:
        return UIA_ComboBoxControlTypeId;
    case Role::ProgressBar:
        return UIA_ProgressBarControlTypeId;
    case Role::List:
        return UIA_ListControlTypeId;
    case Role::Menu:
        return UIA_MenuControlTypeId;
    case Role::MenuItem:
        return UIA_MenuItemControlTypeId;
    case Role::Link:
        return UIA_HyperlinkControlTypeId;
    case Role::ScrollArea:
    case Role::Dialog:
    case Role::PlayArea:
        return UIA_PaneControlTypeId;
    }

    return UIA_CustomControlTypeId;
}

bool WindowsAccessibilityElement::hasPattern(const AccessibilityElement& element, PATTERNID pattern) noexcept {
    using Role = AccessibilityElement::Role;
    switch (pattern) {
    case UIA_InvokePatternId:
        return element.can(AccessibilityElement::Activate) && (element.role == Role::Button || element.role == Role::Image || element.role == Role::Text || element.role == Role::Group || element.role == Role::List || element.role == Role::MenuItem || element.role == Role::Link);
    case UIA_TogglePatternId:
        return element.role == Role::CheckBox || element.role == Role::Switch;
    case UIA_RangeValuePatternId:
        return hasRange(element);
    case UIA_ValuePatternId:
        return element.role == Role::TextField || hasRange(element) || (!element.value.empty() && element.role != Role::ComboBox);
    case UIA_SelectionItemPatternId:
        return element.role == Role::Tab || element.role == Role::RadioButton;
    case UIA_ExpandCollapsePatternId:
        return element.role == Role::ComboBox;
    case UIA_TextPatternId:
        return !element.text.graphemes.empty();
    default:
        return false;
    }
}

LiveSetting WindowsAccessibilityElement::getLiveSetting(AccessibilityElement::Live live) noexcept {
    switch (live) {
    case AccessibilityElement::Live::Off:
        return LiveSetting::Off;
    case AccessibilityElement::Live::Polite:
        return LiveSetting::Polite;
    case AccessibilityElement::Live::Assertive:
        return LiveSetting::Assertive;
    }

    return LiveSetting::Off;
}

bool WindowsAccessibilityElement::hasRange(const AccessibilityElement& element) noexcept {
    return element.role == AccessibilityElement::Role::Slider || element.role == AccessibilityElement::Role::ProgressBar;
}

bool WindowsAccessibilityElement::isSelected(const AccessibilityElement& element) noexcept {
    return element.has(AccessibilityElement::Selected) || (element.role == AccessibilityElement::Role::RadioButton && element.has(AccessibilityElement::Checked));
}

double WindowsAccessibilityElement::readNumber(const std::string& text) noexcept {
    double number = 0.0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

std::shared_ptr<WindowsAccessibilityTree> WindowsAccessibilityElement::lockTree() const {
    return tree.lock();
}

std::optional<AccessibilityElement> WindowsAccessibilityElement::read() const {
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    return owner != nullptr ? owner->find(id) : std::nullopt;
}

// A range takes a new number as text as well and moves a step toward it, and an element whose text a screen reader replaces takes the new text in place of all of its characters.
HRESULT WindowsAccessibilityElement::setText(LPCWSTR value) {
    if (value == nullptr) {
        return E_INVALIDARG;
    }

    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    if (hasRange(*element)) {
        wchar_t* end = nullptr;
        const double number = std::wcstod(value, &end);
        return end != value ? SetValue(number) : E_INVALIDARG;
    }

    const auto characters = static_cast<std::uint32_t>(element->text.graphemes.size());
    return perform({.action = AccessibilityElement::ReplaceText, .selectionStart = 0, .selectionEnd = characters, .text = core::WideText::toUtf8(value)});
}

HRESULT WindowsAccessibilityElement::getSelection(SAFEARRAY** ranges) const {
    *ranges = nullptr;
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> selection = WindowsAccessibilityTextRange::create(tree, id, element->text.selectionStart, element->text.selectionEnd);
    return WindowsAccessibilityTextRange::returnArray(selection.Get(), ranges);
}

// Every character of the element shows wherever the element shows, so the whole text is visible.
HRESULT WindowsAccessibilityElement::getVisibleRanges(SAFEARRAY** ranges) const {
    *ranges = nullptr;
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const auto characters = static_cast<std::uint32_t>(element->text.graphemes.size());
    const Microsoft::WRL::ComPtr<WindowsAccessibilityTextRange> visible = WindowsAccessibilityTextRange::create(tree, id, 0, characters);
    return WindowsAccessibilityTextRange::returnArray(visible.Get(), ranges);
}

// The text of an element holds no objects, so the range of a child of the element is the empty range at the start of its text.
HRESULT WindowsAccessibilityElement::rangeFromChild(IRawElementProviderSimple* child, ITextRangeProvider** range) const {
    *range = nullptr;
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    if (owner == nullptr || !owner->find(id)) {
        return kElementNotAvailable;
    }

    for (const std::uint64_t descendant : owner->getChildren(id)) {
        const Microsoft::WRL::ComPtr<WindowsAccessibilityElement> provider = owner->getProvider(descendant);
        if (child != nullptr && static_cast<IRawElementProviderSimple*>(provider.Get()) == child) {
            *range = WindowsAccessibilityTextRange::create(tree, id, 0, 0).Detach();
            return S_OK;
        }
    }

    return E_INVALIDARG;
}

HRESULT WindowsAccessibilityElement::rangeFromPoint(ITextRangeProvider** range) const {
    *range = nullptr;
    if (!read()) {
        return kElementNotAvailable;
    }

    *range = WindowsAccessibilityTextRange::create(tree, id, 0, 0).Detach();
    return S_OK;
}

HRESULT WindowsAccessibilityElement::getDocumentRange(ITextRangeProvider** range) const {
    *range = nullptr;
    const std::optional<AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const auto characters = static_cast<std::uint32_t>(element->text.graphemes.size());
    *range = WindowsAccessibilityTextRange::create(tree, id, 0, characters).Detach();
    return S_OK;
}

HRESULT WindowsAccessibilityElement::returnFragment(std::uint64_t element, IRawElementProviderFragment** found) const {
    const std::shared_ptr<WindowsAccessibilityTree> owner = lockTree();
    if (owner == nullptr) {
        return kElementNotAvailable;
    }

    *found = owner->getProvider(element).Detach();
    return S_OK;
}

} // namespace haylen::platform
