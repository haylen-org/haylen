#include "runtime/windows/AccessibilityElement.hpp"

#include <oleauto.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <cwchar>
#include <string>
#include <utility>
#include <vector>

#include "core/WideText.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#include "runtime/windows/AccessibilityHostedWindow.hpp"
#include "runtime/windows/AccessibilityRoot.hpp"
#include "runtime/windows/AccessibilityTextRange.hpp"
#include "runtime/windows/AccessibilityTree.hpp"

namespace haylen::platform::windows {

AccessibilityElement::AccessibilityElement(std::weak_ptr<AccessibilityTree> owner, std::uint64_t element) noexcept : tree(std::move(owner)), id(element) {}

IFACEMETHODIMP AccessibilityElement::QueryInterface(REFIID interfaceId, void** object) {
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
    } else if (interfaceId == __uuidof(IScrollProvider)) {
        *object = static_cast<IScrollProvider*>(this);
    } else if (interfaceId == __uuidof(IScrollItemProvider)) {
        *object = static_cast<IScrollItemProvider*>(this);
    } else {
        *object = nullptr;
        return E_NOINTERFACE;
    }

    AddRef();
    return S_OK;
}

IFACEMETHODIMP_(ULONG) AccessibilityElement::AddRef() {
    return ++references;
}

IFACEMETHODIMP_(ULONG) AccessibilityElement::Release() {
    const ULONG left = --references;
    if (left == 0) {
        delete this;
    }

    return left;
}

IFACEMETHODIMP AccessibilityElement::get_ProviderOptions(ProviderOptions* options) {
    *options = static_cast<ProviderOptions>(ProviderOptions_ServerSideProvider | ProviderOptions_UseComThreading);
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::GetPatternProvider(PATTERNID pattern, IUnknown** provider) {
    *provider = nullptr;
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    if (hasPattern(*element, pattern)) {
        *provider = static_cast<IRawElementProviderSimple*>(this);
        AddRef();
    }

    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::GetPropertyValue(PROPERTYID property, VARIANT* value) {
    value->vt = VT_EMPTY;
    const std::optional<platform::AccessibilityElement> element = read();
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
    case UIA_LocalizedControlTypePropertyId:
        // An empty answer lets UI Automation name the control type, so only a role that the app or a plugin names answers.
        if (!element->roleDescription.empty()) {
            text(element->roleDescription);
        }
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
        flag(!element->has(platform::AccessibilityElement::Disabled));
        break;
    case UIA_IsKeyboardFocusablePropertyId:
        flag(element->can(platform::AccessibilityElement::Focus));
        break;
    case UIA_HasKeyboardFocusPropertyId: {
        const std::shared_ptr<AccessibilityTree> owner = lockTree();
        flag(owner != nullptr && owner->getFocused() == id);
        break;
    }
    case UIA_IsControlElementPropertyId:
    case UIA_IsContentElementPropertyId:
        flag(true);
        break;
    case UIA_IsDialogPropertyId:
        flag(element->role == platform::AccessibilityElement::Role::Dialog);
        break;
    case UIA_HeadingLevelPropertyId:
        value->vt = VT_I4;
        value->lVal = element->role == platform::AccessibilityElement::Role::Heading ? HeadingLevel1 : HeadingLevel_None;
        break;
    case UIA_LiveSettingPropertyId:
        value->vt = VT_I4;
        value->lVal = getLiveSetting(element->live);
        break;
    case UIA_PositionInSetPropertyId:
    case UIA_SizeOfSetPropertyId: {
        const std::shared_ptr<AccessibilityTree> owner = lockTree();
        if (const std::optional<std::pair<std::uint32_t, std::uint32_t>> place = owner != nullptr ? owner->findItemPlace(id) : std::nullopt) {
            value->vt = VT_I4;
            value->lVal = static_cast<LONG>(property == UIA_PositionInSetPropertyId ? place->first : place->second);
        }

        break;
    }
    case UIA_ItemStatusPropertyId:
        if (element->has(platform::AccessibilityElement::Busy)) {
            value->vt = VT_BSTR;
            value->bstrVal = SysAllocString(L"Busy");
        }

        break;
    default:
        break;
    }

    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::get_HostRawElementProvider(IRawElementProviderSimple** provider) {
    *provider = nullptr;
    return S_OK;
}

// The parent of an element at the top is the root, and the siblings of an element are the children of its parent in their order. The child window of the native view of an element follows its children as its last child.
IFACEMETHODIMP AccessibilityElement::Navigate(NavigateDirection direction, IRawElementProviderFragment** found) {
    *found = nullptr;
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    const std::optional<platform::AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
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
        const bool last = direction == NavigateDirection_LastChild || descendants.empty();
        if (last) {
            Microsoft::WRL::ComPtr<AccessibilityHostedWindow> hosted = owner->getHostedProvider(*element);
            if (hosted != nullptr) {
                *found = hosted.Detach();
                return S_OK;
            }
        }

        if (descendants.empty()) {
            return S_OK;
        }

        return returnFragment(direction == NavigateDirection_FirstChild ? descendants.front() : descendants.back(), found);
    }
    case NavigateDirection_NextSibling:
    case NavigateDirection_PreviousSibling: {
        const std::optional<platform::AccessibilityElement> parent = owner->find(element->parent);
        const std::vector<std::uint64_t> siblings = owner->getChildren(parent ? element->parent : 0);
        const auto position = std::ranges::find(siblings, id);
        if (position == siblings.end()) {
            return S_OK;
        }

        if (direction == NavigateDirection_PreviousSibling) {
            return position != siblings.begin() ? returnFragment(*(position - 1), found) : S_OK;
        }

        if (position + 1 != siblings.end()) {
            return returnFragment(*(position + 1), found);
        }

        if (parent) {
            *found = owner->getHostedProvider(*parent).Detach();
        }

        return S_OK;
    }
    }

    return S_OK;
}

// The runtime id joins the mark of a fragment with the id of the element in two halves of 32 bits.
IFACEMETHODIMP AccessibilityElement::GetRuntimeId(SAFEARRAY** runtimeId) {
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

IFACEMETHODIMP AccessibilityElement::get_BoundingRectangle(UiaRect* rectangle) {
    *rectangle = {};
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    const std::optional<platform::AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return kElementNotAvailable;
    }

    const math::Rect2D screen = owner->toScreen(element->bounds);
    *rectangle = {.left = screen.x, .top = screen.y, .width = screen.width, .height = screen.height};
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::GetEmbeddedFragmentRoots(SAFEARRAY** roots) {
    *roots = nullptr;
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::SetFocus() {
    return perform({.action = platform::AccessibilityElement::Focus});
}

IFACEMETHODIMP AccessibilityElement::get_FragmentRoot(IRawElementProviderFragmentRoot** found) {
    *found = nullptr;
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    if (owner == nullptr) {
        return kElementNotAvailable;
    }

    *found = owner->getRoot().Detach();
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::Invoke() {
    return perform({.action = platform::AccessibilityElement::Activate});
}

IFACEMETHODIMP AccessibilityElement::Toggle() {
    return perform({.action = platform::AccessibilityElement::Activate});
}

IFACEMETHODIMP AccessibilityElement::get_ToggleState(ToggleState* state) {
    const std::optional<platform::AccessibilityElement> element = read();
    *state = element && element->has(platform::AccessibilityElement::Checked) ? ToggleState_On : ToggleState_Off;
    return element ? S_OK : kElementNotAvailable;
}

// The engine knows the number of a value and not its range, so a new value moves the control one step toward it.
IFACEMETHODIMP AccessibilityElement::SetValue(double value) {
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const double current = readNumber(element->value);
    if (value > current) {
        return perform({.action = platform::AccessibilityElement::Increment});
    }

    if (value < current) {
        return perform({.action = platform::AccessibilityElement::Decrement});
    }

    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::get_Value(double* value) {
    const std::optional<platform::AccessibilityElement> element = read();
    *value = element ? readNumber(element->value) : 0.0;
    return element ? S_OK : kElementNotAvailable;
}

// A range moves while the control takes steps, and an element whose text a screen reader replaces takes a new value.
IFACEMETHODIMP AccessibilityElement::get_IsReadOnly(BOOL* readOnly) {
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        *readOnly = TRUE;
        return kElementNotAvailable;
    }

    const bool steps = hasRange(*element) && element->can(platform::AccessibilityElement::Increment);
    const bool editable = element->can(platform::AccessibilityElement::ReplaceText) && !element->has(platform::AccessibilityElement::Disabled);
    *readOnly = steps || editable ? FALSE : TRUE;
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::get_Maximum(double* value) {
    return get_Value(value);
}

IFACEMETHODIMP AccessibilityElement::get_Minimum(double* value) {
    return get_Value(value);
}

IFACEMETHODIMP AccessibilityElement::get_LargeChange(double* value) {
    *value = 0.0;
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::get_SmallChange(double* value) {
    *value = 0.0;
    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::SetValue(LPCWSTR value) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return setText(value); });
}

IFACEMETHODIMP AccessibilityElement::get_Value(BSTR* value) {
    const std::optional<platform::AccessibilityElement> element = read();
    *value = SysAllocString(element ? core::WideText::toWide(element->value).c_str() : L"");
    return element ? S_OK : kElementNotAvailable;
}

IFACEMETHODIMP AccessibilityElement::Select() {
    return perform({.action = platform::AccessibilityElement::Activate});
}

IFACEMETHODIMP AccessibilityElement::AddToSelection() {
    return perform({.action = platform::AccessibilityElement::Activate});
}

IFACEMETHODIMP AccessibilityElement::RemoveFromSelection() {
    return kInvalidOperation;
}

IFACEMETHODIMP AccessibilityElement::get_IsSelected(BOOL* selected) {
    const std::optional<platform::AccessibilityElement> element = read();
    *selected = element && isSelected(*element) ? TRUE : FALSE;
    return element ? S_OK : kElementNotAvailable;
}

IFACEMETHODIMP AccessibilityElement::get_SelectionContainer(IRawElementProviderSimple** container) {
    *container = nullptr;
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    const std::optional<platform::AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (element && owner->find(element->parent)) {
        *container = owner->getProvider(element->parent).Detach();
    }

    return S_OK;
}

IFACEMETHODIMP AccessibilityElement::Expand() {
    const std::optional<platform::AccessibilityElement> element = read();
    return element && !element->has(platform::AccessibilityElement::Expanded) ? perform({.action = platform::AccessibilityElement::Activate}) : S_OK;
}

IFACEMETHODIMP AccessibilityElement::Collapse() {
    const std::optional<platform::AccessibilityElement> element = read();
    return element && element->has(platform::AccessibilityElement::Expanded) ? perform({.action = platform::AccessibilityElement::Activate}) : S_OK;
}

IFACEMETHODIMP AccessibilityElement::get_ExpandCollapseState(ExpandCollapseState* state) {
    const std::optional<platform::AccessibilityElement> element = read();
    *state = element && element->has(platform::AccessibilityElement::Expanded) ? ExpandCollapseState_Expanded : ExpandCollapseState_Collapsed;
    return element ? S_OK : kElementNotAvailable;
}

IFACEMETHODIMP AccessibilityElement::GetSelection(SAFEARRAY** ranges) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getSelection(ranges); });
}

IFACEMETHODIMP AccessibilityElement::GetVisibleRanges(SAFEARRAY** ranges) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getVisibleRanges(ranges); });
}

IFACEMETHODIMP AccessibilityElement::RangeFromChild(IRawElementProviderSimple* child, ITextRangeProvider** range) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return rangeFromChild(child, range); });
}

// The engine knows where the element lies and not where each of its characters lies, so every point falls at the start of its text.
IFACEMETHODIMP AccessibilityElement::RangeFromPoint(UiaPoint, ITextRangeProvider** range) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return rangeFromPoint(range); });
}

IFACEMETHODIMP AccessibilityElement::get_DocumentRange(ITextRangeProvider** range) {
    return BoundaryGuard::run(__func__, E_FAIL, [&] { return getDocumentRange(range); });
}

// A text of the engine has one selection, which is its caret when it selects nothing.
IFACEMETHODIMP AccessibilityElement::get_SupportedTextSelection(SupportedTextSelection* selection) {
    *selection = SupportedTextSelection_Single;
    return S_OK;
}

HRESULT AccessibilityElement::perform(platform::Accessibility::Request request) const {
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    const std::optional<platform::AccessibilityElement> element = owner != nullptr ? owner->find(id) : std::nullopt;
    if (!element) {
        return kElementNotAvailable;
    }

    if (element->has(platform::AccessibilityElement::Disabled)) {
        return kElementNotEnabled;
    }

    if (!element->can(request.action)) {
        return kInvalidOperation;
    }

    request.element = id;
    owner->perform(request);
    return S_OK;
}

CONTROLTYPEID AccessibilityElement::getControlType(platform::AccessibilityElement::Role role) noexcept {
    using Role = platform::AccessibilityElement::Role;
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

bool AccessibilityElement::hasPattern(const platform::AccessibilityElement& element, PATTERNID pattern) noexcept {
    using Role = platform::AccessibilityElement::Role;
    switch (pattern) {
    case UIA_InvokePatternId:
        return element.can(platform::AccessibilityElement::Activate) && (element.role == Role::Button || element.role == Role::Image || element.role == Role::Text || element.role == Role::Group || element.role == Role::List || element.role == Role::MenuItem || element.role == Role::Link);
    case UIA_TogglePatternId:
        return element.role == Role::CheckBox || element.role == Role::Switch;
    case UIA_RangeValuePatternId:
        return hasRange(element);
    case UIA_ValuePatternId:
        return element.role == Role::TextField || hasRange(element) || !element.value.empty();
    case UIA_SelectionItemPatternId:
        return element.role == Role::Tab || element.role == Role::RadioButton;
    case UIA_ExpandCollapsePatternId:
        return element.role == Role::ComboBox;
    case UIA_TextPatternId:
        return !element.text.graphemes.empty();
    case UIA_ScrollPatternId:
        return element.scrollShown > 0.0F;
    case UIA_ScrollItemPatternId:
        return element.can(platform::AccessibilityElement::ScrollIntoView);
    default:
        return false;
    }
}

// The engine scrolls by whole pages, so the small steps of a reader take a page too, and the axis that the content does not scroll along takes none.
IFACEMETHODIMP AccessibilityElement::Scroll(ScrollAmount horizontal, ScrollAmount vertical) {
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const bool sideways = element->has(platform::AccessibilityElement::Sideways);
    const ScrollAmount amount = sideways ? horizontal : vertical;
    if ((sideways ? vertical : horizontal) != ScrollAmount_NoAmount) {
        return kInvalidOperation;
    }

    if (amount == ScrollAmount_NoAmount) {
        return S_OK;
    }

    const bool forward = amount == ScrollAmount_LargeIncrement || amount == ScrollAmount_SmallIncrement;
    return perform({.action = forward ? platform::AccessibilityElement::ScrollForward : platform::AccessibilityElement::ScrollBackward});
}

// A place that a reader asks for moves the content a page toward it.
IFACEMETHODIMP AccessibilityElement::SetScrollPercent(double horizontal, double vertical) {
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const bool sideways = element->has(platform::AccessibilityElement::Sideways);
    const double target = sideways ? horizontal : vertical;
    if ((sideways ? vertical : horizontal) != UIA_ScrollPatternNoScroll) {
        return kInvalidOperation;
    }

    const double current = static_cast<double>(element->scrollPosition) * 100.0;
    if (target == UIA_ScrollPatternNoScroll || target == current) {
        return S_OK;
    }

    return perform({.action = target > current ? platform::AccessibilityElement::ScrollForward : platform::AccessibilityElement::ScrollBackward});
}

IFACEMETHODIMP AccessibilityElement::get_HorizontalScrollPercent(double* percent) {
    return getScrollPercent(true, percent);
}

IFACEMETHODIMP AccessibilityElement::get_VerticalScrollPercent(double* percent) {
    return getScrollPercent(false, percent);
}

IFACEMETHODIMP AccessibilityElement::get_HorizontalViewSize(double* percent) {
    return getViewSize(true, percent);
}

IFACEMETHODIMP AccessibilityElement::get_VerticalViewSize(double* percent) {
    return getViewSize(false, percent);
}

IFACEMETHODIMP AccessibilityElement::get_HorizontallyScrollable(BOOL* scrollable) {
    return getScrollable(true, scrollable);
}

IFACEMETHODIMP AccessibilityElement::get_VerticallyScrollable(BOOL* scrollable) {
    return getScrollable(false, scrollable);
}

IFACEMETHODIMP AccessibilityElement::ScrollIntoView() {
    return perform({.action = platform::AccessibilityElement::ScrollIntoView});
}

HRESULT AccessibilityElement::getScrollPercent(bool sideways, double* percent) const {
    const std::optional<platform::AccessibilityElement> element = read();
    const bool scrolls = element && element->scrollShown > 0.0F && element->has(platform::AccessibilityElement::Sideways) == sideways;
    *percent = scrolls ? static_cast<double>(element->scrollPosition) * 100.0 : UIA_ScrollPatternNoScroll;
    return element ? S_OK : kElementNotAvailable;
}

// The whole content shows along the axis that it does not scroll along.
HRESULT AccessibilityElement::getViewSize(bool sideways, double* percent) const {
    const std::optional<platform::AccessibilityElement> element = read();
    const bool scrolls = element && element->scrollShown > 0.0F && element->has(platform::AccessibilityElement::Sideways) == sideways;
    *percent = scrolls ? static_cast<double>(element->scrollShown) * 100.0 : 100.0;
    return element ? S_OK : kElementNotAvailable;
}

HRESULT AccessibilityElement::getScrollable(bool sideways, BOOL* scrollable) const {
    const std::optional<platform::AccessibilityElement> element = read();
    *scrollable = element && element->scrollShown > 0.0F && element->has(platform::AccessibilityElement::Sideways) == sideways ? TRUE : FALSE;
    return element ? S_OK : kElementNotAvailable;
}

LiveSetting AccessibilityElement::getLiveSetting(platform::AccessibilityElement::Live live) noexcept {
    switch (live) {
    case platform::AccessibilityElement::Live::Off:
        return LiveSetting::Off;
    case platform::AccessibilityElement::Live::Polite:
        return LiveSetting::Polite;
    case platform::AccessibilityElement::Live::Assertive:
        return LiveSetting::Assertive;
    }

    return LiveSetting::Off;
}

bool AccessibilityElement::hasRange(const platform::AccessibilityElement& element) noexcept {
    return element.role == platform::AccessibilityElement::Role::Slider || element.role == platform::AccessibilityElement::Role::ProgressBar;
}

bool AccessibilityElement::isSelected(const platform::AccessibilityElement& element) noexcept {
    return element.has(platform::AccessibilityElement::Selected) || (element.role == platform::AccessibilityElement::Role::RadioButton && element.has(platform::AccessibilityElement::Checked));
}

double AccessibilityElement::readNumber(const std::string& text) noexcept {
    double number = 0.0;
    std::from_chars(text.data(), text.data() + text.size(), number);
    return number;
}

std::shared_ptr<AccessibilityTree> AccessibilityElement::lockTree() const {
    return tree.lock();
}

std::optional<platform::AccessibilityElement> AccessibilityElement::read() const {
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    return owner != nullptr ? owner->find(id) : std::nullopt;
}

// A range takes a new number as text as well and moves a step toward it, and an element whose text a screen reader replaces takes the new text in place of all of its characters.
HRESULT AccessibilityElement::setText(LPCWSTR value) {
    if (value == nullptr) {
        return E_INVALIDARG;
    }

    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    if (hasRange(*element)) {
        wchar_t* end = nullptr;
        const double number = std::wcstod(value, &end);
        return end != value ? SetValue(number) : E_INVALIDARG;
    }

    const auto characters = static_cast<std::uint32_t>(element->text.graphemes.size());
    return perform({.action = platform::AccessibilityElement::ReplaceText, .selectionStart = 0, .selectionEnd = characters, .text = core::WideText::toUtf8(value)});
}

HRESULT AccessibilityElement::getSelection(SAFEARRAY** ranges) const {
    *ranges = nullptr;
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const Microsoft::WRL::ComPtr<AccessibilityTextRange> selection = AccessibilityTextRange::create(tree, id, element->text.selectionStart, element->text.selectionEnd);
    return AccessibilityTextRange::returnArray(selection.Get(), ranges);
}

// Every character of the element shows wherever the element shows, so the whole text is visible.
HRESULT AccessibilityElement::getVisibleRanges(SAFEARRAY** ranges) const {
    *ranges = nullptr;
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const auto characters = static_cast<std::uint32_t>(element->text.graphemes.size());
    const Microsoft::WRL::ComPtr<AccessibilityTextRange> visible = AccessibilityTextRange::create(tree, id, 0, characters);
    return AccessibilityTextRange::returnArray(visible.Get(), ranges);
}

// The text of an element holds no objects, so the range of a child of the element is the empty range at the start of its text.
HRESULT AccessibilityElement::rangeFromChild(IRawElementProviderSimple* child, ITextRangeProvider** range) const {
    *range = nullptr;
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    if (owner == nullptr || !owner->find(id)) {
        return kElementNotAvailable;
    }

    for (const std::uint64_t descendant : owner->getChildren(id)) {
        const Microsoft::WRL::ComPtr<AccessibilityElement> provider = owner->getProvider(descendant);
        if (child != nullptr && static_cast<IRawElementProviderSimple*>(provider.Get()) == child) {
            *range = AccessibilityTextRange::create(tree, id, 0, 0).Detach();
            return S_OK;
        }
    }

    return E_INVALIDARG;
}

HRESULT AccessibilityElement::rangeFromPoint(ITextRangeProvider** range) const {
    *range = nullptr;
    if (!read()) {
        return kElementNotAvailable;
    }

    *range = AccessibilityTextRange::create(tree, id, 0, 0).Detach();
    return S_OK;
}

HRESULT AccessibilityElement::getDocumentRange(ITextRangeProvider** range) const {
    *range = nullptr;
    const std::optional<platform::AccessibilityElement> element = read();
    if (!element) {
        return kElementNotAvailable;
    }

    const auto characters = static_cast<std::uint32_t>(element->text.graphemes.size());
    *range = AccessibilityTextRange::create(tree, id, 0, characters).Detach();
    return S_OK;
}

HRESULT AccessibilityElement::returnFragment(std::uint64_t element, IRawElementProviderFragment** found) const {
    const std::shared_ptr<AccessibilityTree> owner = lockTree();
    if (owner == nullptr) {
        return kElementNotAvailable;
    }

    *found = owner->getProvider(element).Detach();
    return S_OK;
}

} // namespace haylen::platform::windows
