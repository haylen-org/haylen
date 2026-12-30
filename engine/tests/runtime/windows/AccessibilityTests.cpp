#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <span>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/platform/AccessibilityClient.hpp"
#include "platform/AccessibilityElements.hpp"
#include "runtime/windows/AccessibilityElement.hpp"
#include "runtime/windows/AccessibilityHosts.hpp"
#include "runtime/windows/AccessibilityRoot.hpp"
#include "runtime/windows/AccessibilityTree.hpp"

namespace haylen::platform::windows {

// A tree of a group with a button, a check box and a slider, and a field at the top, as UI Automation reads it through its providers.
class WindowsAccessibilityTest : public ::testing::Test {
  protected:
    using Role = platform::AccessibilityElement::Role;
    using Fragment = Microsoft::WRL::ComPtr<IRawElementProviderFragment>;

    WindowsAccessibilityTest() : tree(std::make_shared<AccessibilityTree>(nullptr, [this](const platform::Accessibility::Request& request) { requests.push_back(request); }, hosts)) {
        show(makeElements(true), 2);
    }

    // Gives the tree the elements as an update that replaces the last one.
    void show(const std::vector<platform::AccessibilityElement>& shown, std::uint64_t focused) {
        std::vector<HaylenPlatformAccessibilityElement> values;
        for (const platform::AccessibilityElement& element : shown) {
            values.push_back(AccessibilityClient::Element::toC({.id = element.id, .parent = element.parent, .bounds = element.bounds, .role = AccessibilityElements::toContract(element.role), .label = element.label, .value = element.value, .hint = element.hint, .states = element.states, .actions = element.actions, .live = static_cast<AccessibilityClient::Live>(element.live), .nativeView = element.nativeView, .graphemes = element.text.graphemes, .wordStarts = element.text.wordStarts, .lineStarts = element.text.lineStarts, .selectionStart = element.text.selectionStart, .selectionEnd = element.text.selectionEnd, .itemCount = element.itemCount, .itemPlace = element.itemPlace, .scrollPosition = element.scrollPosition, .scrollShown = element.scrollShown}));
        }

        const AccessibilityElements::Changes changes = elements->apply({.elements = values, .replaces = true, .focused = focused});
        tree->update(elements, changes, {800.0F, 600.0F});
    }

    [[nodiscard]] static std::vector<platform::AccessibilityElement> makeElements(bool withSlider) {
        const auto bits = [](int value) { return static_cast<std::uint16_t>(value); };
        std::vector<platform::AccessibilityElement> elements{
            {.id = 1, .bounds = {0.0F, 0.0F, 400.0F, 300.0F}, .role = Role::Group, .label = "Settings"}, {.id = 2, .parent = 1, .bounds = {10.0F, 10.0F, 100.0F, 40.0F}, .role = Role::Button, .label = "Play", .actions = bits(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate)}, {.id = 3, .parent = 1, .bounds = {10.0F, 60.0F, 100.0F, 40.0F}, .role = Role::CheckBox, .label = "Music", .states = bits(platform::AccessibilityElement::Checked), .actions = bits(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate)}, {.id = 4, .parent = 1, .bounds = {10.0F, 110.0F, 200.0F, 40.0F}, .role = Role::Slider, .label = "Volume", .value = "40", .actions = bits(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Increment | platform::AccessibilityElement::Decrement)}, {.id = 5, .bounds = {0.0F, 300.0F, 400.0F, 40.0F}, .role = Role::TextField, .label = "Name", .value = "Ana", .actions = bits(platform::AccessibilityElement::Focus | platform::AccessibilityElement::ReplaceText)},
        };

        if (!withSlider) {
            std::erase_if(elements, [](const platform::AccessibilityElement& element) { return element.id == 4; });
        }

        return elements;
    }

    [[nodiscard]] static std::wstring readName(IUnknown* provider) {
        if (provider == nullptr) {
            throw std::runtime_error("The tree gave no provider whose name a test reads.");
        }

        Microsoft::WRL::ComPtr<IRawElementProviderSimple> simple;
        VARIANT value{};
        if (FAILED(provider->QueryInterface(IID_PPV_ARGS(&simple))) || FAILED(simple->GetPropertyValue(UIA_NamePropertyId, &value))) {
            throw std::runtime_error("A provider of the tree gave no name.");
        }

        std::wstring name = value.vt == VT_BSTR ? value.bstrVal : L"";
        VariantClear(&value);
        return name;
    }

    // A field that says "Hi" with an emoji on its first line and "there" on its second, with the emoji selected. The emoji is one character of four bytes, which UI Automation counts as two UTF-16 units.
    [[nodiscard]] static platform::AccessibilityElement makeField(std::uint8_t actions) {
        const platform::AccessibilityElement::TextRuns runs{.graphemes = {1, 1, 1, 4, 1, 1, 1, 1, 1, 1}, .wordStarts = {0, 3, 5}, .lineStarts = {0, 5}, .selectionStart = 3, .selectionEnd = 4};
        return {.id = 7, .bounds = {0.0F, 0.0F, 300.0F, 60.0F}, .role = Role::TextField, .label = "Greeting", .value = "Hi \xF0\x9F\x98\x80\nthere", .actions = actions, .text = runs};
    }

    [[nodiscard]] static std::wstring readText(ITextRangeProvider* range) {
        BSTR text = nullptr;
        if (range == nullptr || FAILED(range->GetText(-1, &text)) || text == nullptr) {
            throw std::runtime_error("A range of a text gave no text.");
        }

        std::wstring read(text, SysStringLen(text));
        SysFreeString(text);
        return read;
    }

    // The one range of the selection of a text.
    [[nodiscard]] static Microsoft::WRL::ComPtr<ITextRangeProvider> readSelection(ITextProvider* text) {
        SAFEARRAY* ranges = nullptr;
        if (FAILED(text->GetSelection(&ranges)) || ranges == nullptr) {
            throw std::runtime_error("A text gave no selection.");
        }

        LONG last = -1;
        LONG index = 0;
        Microsoft::WRL::ComPtr<IUnknown> first;
        const bool single = SUCCEEDED(SafeArrayGetUBound(ranges, 1, &last)) && last == 0 && SUCCEEDED(SafeArrayGetElement(ranges, &index, first.GetAddressOf()));
        SafeArrayDestroy(ranges);
        Microsoft::WRL::ComPtr<ITextRangeProvider> range;
        if (!single || FAILED(first.As(&range))) {
            throw std::runtime_error("The selection of a text is not one range.");
        }

        return range;
    }

    [[nodiscard]] static Microsoft::WRL::ComPtr<ITextRangeProvider> getDocument(ITextProvider* text) {
        Microsoft::WRL::ComPtr<ITextRangeProvider> document;
        if (FAILED(text->get_DocumentRange(&document)) || !document) {
            throw std::runtime_error("A text gave no range of its whole text.");
        }

        return document;
    }

    [[nodiscard]] static Fragment navigate(IRawElementProviderFragment* from, NavigateDirection direction) {
        Fragment found;
        if (FAILED(from->Navigate(direction, &found))) {
            throw std::runtime_error("A provider of the tree could not navigate.");
        }

        return found;
    }

    // The provider of an element that the tree holds.
    [[nodiscard]] Microsoft::WRL::ComPtr<AccessibilityElement> getElement(std::uint64_t id) {
        Microsoft::WRL::ComPtr<AccessibilityElement> element = tree->getProvider(id);
        if (!element) {
            throw std::runtime_error("The tree has no provider of the element " + std::to_string(id) + ".");
        }

        return element;
    }

    // The provider of a pattern of an element, or nothing for a pattern that the element lacks.
    template <typename Pattern> [[nodiscard]] Microsoft::WRL::ComPtr<Pattern> getPattern(std::uint64_t id, PATTERNID pattern) {
        Microsoft::WRL::ComPtr<IUnknown> provider;
        if (FAILED(getElement(id)->GetPatternProvider(pattern, &provider))) {
            throw std::runtime_error("The element " + std::to_string(id) + " gave no answer about a pattern.");
        }

        Microsoft::WRL::ComPtr<Pattern> found;
        if (provider && FAILED(provider.As(&found))) {
            throw std::runtime_error("The pattern of the element " + std::to_string(id) + " has another interface.");
        }

        return found;
    }

    // Counts an answer that is neither a value nor that the element left the tree, and tells whether it is a value.
    [[nodiscard]] static bool isValue(HRESULT answer, std::atomic<int>& wrong) {
        wrong += FAILED(answer) && answer != AccessibilityElement::kElementNotAvailable ? 1 : 0;
        return SUCCEEDED(answer);
    }

    // Reads the properties, the place and the text of a fragment, as a reader that shows it does.
    static void readFragment(IRawElementProviderFragment* fragment, std::atomic<int>& wrong) {
        Microsoft::WRL::ComPtr<IRawElementProviderSimple> simple;
        if (!isValue(fragment->QueryInterface(IID_PPV_ARGS(&simple)), wrong)) {
            return;
        }

        for (const PROPERTYID property : {UIA_NamePropertyId, UIA_ControlTypePropertyId, UIA_HasKeyboardFocusPropertyId, UIA_IsEnabledPropertyId, UIA_PositionInSetPropertyId}) {
            VARIANT value{};
            if (isValue(simple->GetPropertyValue(property, &value), wrong)) {
                VariantClear(&value);
            }
        }

        UiaRect bounds{};
        static_cast<void>(isValue(fragment->get_BoundingRectangle(&bounds), wrong));
        Microsoft::WRL::ComPtr<IRawElementProviderFragmentRoot> top;
        static_cast<void>(isValue(fragment->get_FragmentRoot(&top), wrong));

        Microsoft::WRL::ComPtr<IUnknown> pattern;
        Microsoft::WRL::ComPtr<ITextProvider> text;
        Microsoft::WRL::ComPtr<ITextRangeProvider> document;
        if (!isValue(simple->GetPatternProvider(UIA_TextPatternId, &pattern), wrong) || !pattern || FAILED(pattern.As(&text)) || !isValue(text->get_DocumentRange(&document), wrong)) {
            return;
        }

        BSTR content = nullptr;
        if (isValue(document->GetText(-1, &content), wrong)) {
            SysFreeString(content);
        }
    }

    // Reads the whole tree from its root down, where an element that leaves ends its branch.
    static void readBranch(IRawElementProviderFragment* parent, std::atomic<int>& wrong) {
        Fragment child;
        if (!isValue(parent->Navigate(NavigateDirection_FirstChild, &child), wrong)) {
            return;
        }

        while (child) {
            readFragment(child.Get(), wrong);
            readBranch(child.Get(), wrong);
            Fragment next;
            if (!isValue(child->Navigate(NavigateDirection_NextSibling, &next), wrong)) {
                return;
            }

            child = next;
        }
    }

    std::vector<platform::Accessibility::Request> requests;
    std::shared_ptr<AccessibilityElements> elements = std::make_shared<AccessibilityElements>();
    std::shared_ptr<AccessibilityHosts> hosts = std::make_shared<AccessibilityHosts>();
    std::shared_ptr<AccessibilityTree> tree;
};

TEST_F(WindowsAccessibilityTest, NavigatesTheElementsFromTheRoot) {
    const Microsoft::WRL::ComPtr<AccessibilityRoot> root = tree->getRoot();
    const Fragment group = navigate(root.Get(), NavigateDirection_FirstChild);
    ASSERT_TRUE(group);
    EXPECT_EQ(readName(group.Get()), L"Settings");
    const Fragment play = navigate(group.Get(), NavigateDirection_FirstChild);
    ASSERT_TRUE(play);
    EXPECT_EQ(readName(play.Get()), L"Play");
    EXPECT_EQ(readName(navigate(play.Get(), NavigateDirection_NextSibling).Get()), L"Music");
    EXPECT_FALSE(navigate(play.Get(), NavigateDirection_PreviousSibling));
    EXPECT_EQ(readName(navigate(group.Get(), NavigateDirection_LastChild).Get()), L"Volume");
    EXPECT_EQ(readName(navigate(root.Get(), NavigateDirection_LastChild).Get()), L"Name");
    EXPECT_EQ(readName(navigate(play.Get(), NavigateDirection_Parent).Get()), L"Settings");

    // The parent of an element at the top is the root of the window.
    Microsoft::WRL::ComPtr<IUnknown> parent;
    ASSERT_HRESULT_SUCCEEDED(navigate(group.Get(), NavigateDirection_Parent).As(&parent));
    Microsoft::WRL::ComPtr<IUnknown> rootIdentity;
    ASSERT_HRESULT_SUCCEEDED(root.As(&rootIdentity));
    EXPECT_EQ(parent.Get(), rootIdentity.Get());
}

// The child window of a native view follows the elements of its node as its last child, and the root names that provider in place of the one that UI Automation keeps for the window, so Narrator reads the view inside its node.
TEST_F(WindowsAccessibilityTest, PutsTheWindowOfANativeViewInsideTheElementOfItsNode) {
    const HWND window = GetDesktopWindow();
    hosts->add(9, window);
    std::vector<platform::AccessibilityElement> shown = makeElements(true);
    shown[0].nativeView = 9;
    show(shown, 2);

    const Fragment group = navigate(tree->getRoot().Get(), NavigateDirection_FirstChild);
    ASSERT_TRUE(group);
    const Fragment hosted = navigate(group.Get(), NavigateDirection_LastChild);
    ASSERT_TRUE(hosted);
    EXPECT_EQ(readName(navigate(hosted.Get(), NavigateDirection_Parent).Get()), L"Settings");
    EXPECT_EQ(readName(navigate(hosted.Get(), NavigateDirection_PreviousSibling).Get()), L"Volume");
    EXPECT_FALSE(navigate(hosted.Get(), NavigateDirection_NextSibling));
    const Fragment afterVolume = navigate(getElement(4).Get(), NavigateDirection_NextSibling);
    ASSERT_TRUE(afterVolume);
    EXPECT_EQ(readName(navigate(afterVolume.Get(), NavigateDirection_Parent).Get()), L"Settings");

    Microsoft::WRL::ComPtr<IRawElementProviderSimple> overridden;
    ASSERT_HRESULT_SUCCEEDED(tree->getRoot()->GetOverrideProviderForHwnd(window, &overridden));
    ASSERT_TRUE(overridden);
    // UI Automation reads the window without an end unless the provider says that it overrides the one of the window.
    ProviderOptions options{};
    ASSERT_HRESULT_SUCCEEDED(overridden->get_ProviderOptions(&options));
    EXPECT_NE(options & ProviderOptions_OverrideProvider, 0);
    Microsoft::WRL::ComPtr<IRawElementProviderSimple> other;
    ASSERT_HRESULT_SUCCEEDED(tree->getRoot()->GetOverrideProviderForHwnd(nullptr, &other));
    EXPECT_FALSE(other);

    hosts->remove(9);
    EXPECT_EQ(readName(navigate(group.Get(), NavigateDirection_LastChild).Get()), L"Volume");
}

// UI Automation reads from threads of its own while the frame thread changes the elements, takes them away and closes the tree, so every answer is a value or that the element left.
TEST_F(WindowsAccessibilityTest, AnswersReadersOnThreadsOfTheirOwnWhileTheElementsChange) {
    constexpr int kReaders = 4;
    constexpr int kWalks = 300;
    constexpr int kUpdates = 200000;
    std::atomic<int> wrong = 0;
    std::array<std::atomic<int>, kReaders> walks{};
    ProviderOptions options{};
    ASSERT_HRESULT_SUCCEEDED(tree->getRoot()->get_ProviderOptions(&options));
    EXPECT_EQ(options & ProviderOptions_UseComThreading, 0) << "A reader waits for the thread of the window.";

    {
        std::vector<std::jthread> readers;
        for (std::atomic<int>& walk : walks) {
            // clang-format off
            readers.emplace_back([this, &wrong, &walk](const std::stop_token& stop) {
                const Microsoft::WRL::ComPtr<AccessibilityRoot> root = tree->getRoot();
                while (!stop.stop_requested()) {
                    readBranch(root.Get(), wrong);
                    Fragment found;
                    static_cast<void>(isValue(root->ElementProviderFromPoint(20.0, 20.0, &found), wrong));
                    static_cast<void>(isValue(root->GetFocus(&found), wrong));
                    ++walk;
                }
            });
            // clang-format on
        }

        // Every update shows other elements, as a new screen does, so the readers ask for providers that the tree makes and lets go of all the time.
        const auto isDone = [&walks] { return std::ranges::all_of(walks, [](const std::atomic<int>& walk) { return walk >= kWalks; }); };
        for (int update = 0; update < kUpdates && !isDone(); ++update) {
            std::vector<platform::AccessibilityElement> shown = makeElements(update % 2 == 0);
            shown.push_back(makeField(0));
            shown[0].nativeView = 9;
            const std::uint64_t screen = static_cast<std::uint64_t>(update % 50) * 10;
            for (platform::AccessibilityElement& element : shown) {
                element.id += screen;
                element.parent += element.parent != 0 ? screen : 0;
            }

            show(shown, screen + (update % 3 == 0 ? 2 : 5));
            if (update % 2 == 0) {
                hosts->add(9, GetDesktopWindow());
            } else {
                hosts->remove(9);
            }

            if (update % 100 == 99) {
                tree->disconnect();
            }
        }
    }

    EXPECT_EQ(wrong, 0);
    EXPECT_TRUE(std::ranges::all_of(walks, [](const std::atomic<int>& walk) { return walk >= kWalks; })) << "A reader read the tree too few times.";
}

TEST_F(WindowsAccessibilityTest, GivesEachKindItsControlTypeAndPatterns) {
    VARIANT type{};
    ASSERT_HRESULT_SUCCEEDED(getElement(2)->GetPropertyValue(UIA_ControlTypePropertyId, &type));
    EXPECT_EQ(type.lVal, static_cast<LONG>(UIA_ButtonControlTypeId));
    const Microsoft::WRL::ComPtr<IInvokeProvider> play = getPattern<IInvokeProvider>(2, UIA_InvokePatternId);
    ASSERT_TRUE(play);
    EXPECT_HRESULT_SUCCEEDED(play->Invoke());
    EXPECT_FALSE(getPattern<IToggleProvider>(2, UIA_TogglePatternId));

    const Microsoft::WRL::ComPtr<IToggleProvider> music = getPattern<IToggleProvider>(3, UIA_TogglePatternId);
    ASSERT_TRUE(music);
    ToggleState state = ToggleState_Off;
    ASSERT_HRESULT_SUCCEEDED(music->get_ToggleState(&state));
    EXPECT_EQ(state, ToggleState_On);
    EXPECT_HRESULT_SUCCEEDED(music->Toggle());

    // A slider moves one step toward a new value, since the engine knows its number and not its range.
    const Microsoft::WRL::ComPtr<IRangeValueProvider> volume = getPattern<IRangeValueProvider>(4, UIA_RangeValuePatternId);
    ASSERT_TRUE(volume);
    double current = 0.0;
    ASSERT_HRESULT_SUCCEEDED(volume->get_Value(&current));
    EXPECT_DOUBLE_EQ(current, 40.0);
    EXPECT_HRESULT_SUCCEEDED(volume->SetValue(55.0));
    EXPECT_HRESULT_SUCCEEDED(volume->SetValue(10.0));

    // A field whose text a screen reader replaces tells that it can be edited.
    const Microsoft::WRL::ComPtr<IValueProvider> name = getPattern<IValueProvider>(5, UIA_ValuePatternId);
    ASSERT_TRUE(name);
    BSTR text = nullptr;
    ASSERT_HRESULT_SUCCEEDED(name->get_Value(&text));
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(std::wstring(text), L"Ana");
    SysFreeString(text);
    BOOL readOnly = TRUE;
    ASSERT_HRESULT_SUCCEEDED(name->get_IsReadOnly(&readOnly));
    EXPECT_EQ(readOnly, FALSE);

    ASSERT_EQ(requests.size(), 4U);
    EXPECT_EQ(requests[0].element, 2U);
    EXPECT_EQ(requests[0].action, platform::AccessibilityElement::Activate);
    EXPECT_EQ(requests[1].element, 3U);
    EXPECT_EQ(requests[2].action, platform::AccessibilityElement::Increment);
    EXPECT_EQ(requests[3].action, platform::AccessibilityElement::Decrement);
}

// Narrator says the number of a range as a share of its minimum and maximum, which the engine does not know, so a slider gives its text through the value pattern as well, the way the other screen readers read it.
TEST_F(WindowsAccessibilityTest, GivesASliderItsValueAsText) {
    const Microsoft::WRL::ComPtr<IValueProvider> volume = getPattern<IValueProvider>(4, UIA_ValuePatternId);
    ASSERT_TRUE(volume);
    BSTR text = nullptr;
    ASSERT_HRESULT_SUCCEEDED(volume->get_Value(&text));
    ASSERT_NE(text, nullptr);
    EXPECT_EQ(std::wstring(text), L"40");
    SysFreeString(text);

    EXPECT_HRESULT_SUCCEEDED(volume->SetValue(L"55"));
    EXPECT_EQ(volume->SetValue(L"loud"), E_INVALIDARG);
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0].action, platform::AccessibilityElement::Increment);
}

// The UI checks the option that a radio group holds, which UI Automation reads as the selected item of the group.
TEST_F(WindowsAccessibilityTest, SelectsTheRadioButtonThatIsChecked) {
    const auto bits = [](int value) { return static_cast<std::uint16_t>(value); };
    const std::vector<platform::AccessibilityElement> options{
        {.id = 1, .role = Role::RadioGroup, .label = "Quality"},
        {.id = 2, .parent = 1, .role = Role::RadioButton, .label = "Low", .actions = bits(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate)},
        {.id = 3, .parent = 1, .role = Role::RadioButton, .label = "High", .states = bits(platform::AccessibilityElement::Checked), .actions = bits(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate)},
    };
    show(options, 2);
    const Microsoft::WRL::ComPtr<ISelectionItemProvider> lowOption = getPattern<ISelectionItemProvider>(2, UIA_SelectionItemPatternId);
    const Microsoft::WRL::ComPtr<ISelectionItemProvider> highOption = getPattern<ISelectionItemProvider>(3, UIA_SelectionItemPatternId);
    ASSERT_TRUE(lowOption);
    ASSERT_TRUE(highOption);
    BOOL low = TRUE;
    ASSERT_HRESULT_SUCCEEDED(lowOption->get_IsSelected(&low));
    EXPECT_EQ(low, FALSE);
    BOOL high = FALSE;
    ASSERT_HRESULT_SUCCEEDED(highOption->get_IsSelected(&high));
    EXPECT_EQ(high, TRUE);
}

// An item of a menu is a menu item of UI Automation that Narrator invokes.
TEST_F(WindowsAccessibilityTest, InvokesAMenuItem) {
    show({{.id = 1, .role = Role::MenuItem, .label = "Rename", .actions = static_cast<std::uint8_t>(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate)}}, 1);
    VARIANT type{};
    ASSERT_HRESULT_SUCCEEDED(getElement(1)->GetPropertyValue(UIA_ControlTypePropertyId, &type));
    EXPECT_EQ(type.lVal, static_cast<LONG>(UIA_MenuItemControlTypeId));

    const Microsoft::WRL::ComPtr<IInvokeProvider> rename = getPattern<IInvokeProvider>(1, UIA_InvokePatternId);
    ASSERT_TRUE(rename);
    EXPECT_HRESULT_SUCCEEDED(rename->Invoke());
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0].element, 1U);
    EXPECT_EQ(requests[0].action, platform::AccessibilityElement::Activate);
}

// A menu holds its items, an area that scrolls is a pane and a link is a hyperlink that Narrator invokes.
TEST_F(WindowsAccessibilityTest, GivesMenusScrollAreasAndLinksTheirControlTypes) {
    show(
        {
            {.id = 1, .role = Role::Menu, .label = "File"},
            {.id = 2, .role = Role::ScrollArea, .label = "Messages"},
            {.id = 3, .parent = 2, .role = Role::Link, .label = "Terms", .actions = static_cast<std::uint8_t>(platform::AccessibilityElement::Focus | platform::AccessibilityElement::Activate)},
        },
        0);

    const std::vector<std::pair<std::uint64_t, CONTROLTYPEID>> expected{{1, UIA_MenuControlTypeId}, {2, UIA_PaneControlTypeId}, {3, UIA_HyperlinkControlTypeId}};
    for (const auto& [id, controlType] : expected) {
        VARIANT type{};
        ASSERT_HRESULT_SUCCEEDED(getElement(id)->GetPropertyValue(UIA_ControlTypePropertyId, &type));
        EXPECT_EQ(type.lVal, static_cast<LONG>(controlType));
    }

    const Microsoft::WRL::ComPtr<IInvokeProvider> terms = getPattern<IInvokeProvider>(3, UIA_InvokePatternId);
    ASSERT_TRUE(terms);
    EXPECT_HRESULT_SUCCEEDED(terms->Invoke());
    ASSERT_EQ(requests.size(), 1U);
    EXPECT_EQ(requests[0].element, 3U);
    EXPECT_EQ(requests[0].action, platform::AccessibilityElement::Activate);
}

TEST_F(WindowsAccessibilityTest, TellsTheFocusAndTheElementUnderAPoint) {
    Fragment focused;
    ASSERT_HRESULT_SUCCEEDED(tree->getRoot()->GetFocus(&focused));
    EXPECT_EQ(readName(focused.Get()), L"Play");
    VARIANT focus{};
    ASSERT_HRESULT_SUCCEEDED(getElement(2)->GetPropertyValue(UIA_HasKeyboardFocusPropertyId, &focus));
    EXPECT_EQ(focus.boolVal, VARIANT_TRUE);

    Fragment found;
    ASSERT_HRESULT_SUCCEEDED(tree->getRoot()->ElementProviderFromPoint(20.0, 70.0, &found));
    EXPECT_EQ(readName(found.Get()), L"Music");
    UiaRect bounds{};
    ASSERT_HRESULT_SUCCEEDED(getElement(4)->get_BoundingRectangle(&bounds));
    EXPECT_DOUBLE_EQ(bounds.top, 110.0);
    EXPECT_DOUBLE_EQ(bounds.width, 200.0);
}

// A provider that a client still holds after its element left the tree answers that the element is gone, and acts on nothing.
TEST_F(WindowsAccessibilityTest, AnswersThatAnElementThatLeftIsGone) {
    const Microsoft::WRL::ComPtr<AccessibilityElement> volume = getElement(4);
    show(makeElements(false), 2);
    VARIANT name{};
    EXPECT_EQ(volume->GetPropertyValue(UIA_NamePropertyId, &name), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
    EXPECT_EQ(volume->SetValue(55.0), static_cast<HRESULT>(UIA_E_ELEMENTNOTAVAILABLE));
    EXPECT_TRUE(requests.empty());
    EXPECT_FALSE(navigate(getElement(3).Get(), NavigateDirection_NextSibling));
}

// A group that moves takes its children with it, though the update gives the group alone.
TEST_F(WindowsAccessibilityTest, MovesTheChildrenOfAGroupThatMoves) {
    const HaylenPlatformAccessibilityElement group = AccessibilityClient::Element::toC({.id = 1, .bounds = {50.0F, 20.0F, 400.0F, 300.0F}, .role = AccessibilityClient::Role::Group, .label = "Settings"});
    const AccessibilityElements::Changes changes = elements->apply({.elements = std::span(&group, 1), .focused = 2});
    tree->update(elements, changes, {800.0F, 600.0F});

    UiaRect bounds{};
    ASSERT_HRESULT_SUCCEEDED(getElement(4)->get_BoundingRectangle(&bounds));
    EXPECT_DOUBLE_EQ(bounds.left, 60.0);
    EXPECT_DOUBLE_EQ(bounds.top, 130.0);
    Fragment found;
    ASSERT_HRESULT_SUCCEEDED(tree->getRoot()->ElementProviderFromPoint(70.0, 140.0, &found));
    EXPECT_EQ(readName(found.Get()), L"Volume");
}

// The text pattern serves the value and the selection of a field in UTF-16 units, where an emoji takes two, and an element without characters has no text pattern.
TEST_F(WindowsAccessibilityTest, ServesTheTextOfAFieldWithItsSelection) {
    show({makeField(static_cast<std::uint8_t>(platform::AccessibilityElement::Focus))}, 7);
    const Microsoft::WRL::ComPtr<ITextProvider> text = getPattern<ITextProvider>(7, UIA_TextPatternId);
    ASSERT_TRUE(text);
    const std::wstring selected = readText(readSelection(text.Get()).Get());
    EXPECT_EQ(selected, L"\U0001F600");
    EXPECT_EQ(selected.size(), 2U);
    const std::wstring whole = readText(getDocument(text.Get()).Get());
    EXPECT_EQ(whole, L"Hi \U0001F600\nthere");
    EXPECT_EQ(whole.size(), 11U);

    SupportedTextSelection supported = SupportedTextSelection_None;
    ASSERT_HRESULT_SUCCEEDED(text->get_SupportedTextSelection(&supported));
    EXPECT_EQ(supported, SupportedTextSelection_Single);
    show(makeElements(true), 2);
    EXPECT_FALSE(getPattern<ITextProvider>(2, UIA_TextPatternId));
}

// A range moves by the characters, the words and the lines of the text runs of the element.
TEST_F(WindowsAccessibilityTest, MovesThroughTheCharactersWordsAndLinesOfTheText) {
    show({makeField(static_cast<std::uint8_t>(platform::AccessibilityElement::Focus))}, 7);
    const Microsoft::WRL::ComPtr<ITextProvider> text = getPattern<ITextProvider>(7, UIA_TextPatternId);
    ASSERT_TRUE(text);

    const Microsoft::WRL::ComPtr<ITextRangeProvider> word = getDocument(text.Get());
    ASSERT_HRESULT_SUCCEEDED(word->ExpandToEnclosingUnit(TextUnit_Word));
    EXPECT_EQ(readText(word.Get()), L"Hi ");
    int moved = 0;
    ASSERT_HRESULT_SUCCEEDED(word->Move(TextUnit_Word, 1, &moved));
    EXPECT_EQ(moved, 1);
    EXPECT_EQ(readText(word.Get()), L"\U0001F600\n");
    ASSERT_HRESULT_SUCCEEDED(word->Move(TextUnit_Word, 2, &moved));
    EXPECT_EQ(moved, 1);
    EXPECT_EQ(readText(word.Get()), L"there");

    const Microsoft::WRL::ComPtr<ITextRangeProvider> line = getDocument(text.Get());
    ASSERT_HRESULT_SUCCEEDED(line->ExpandToEnclosingUnit(TextUnit_Line));
    EXPECT_EQ(readText(line.Get()), L"Hi \U0001F600\n");
    ASSERT_HRESULT_SUCCEEDED(line->Move(TextUnit_Line, 1, &moved));
    EXPECT_EQ(moved, 1);
    EXPECT_EQ(readText(line.Get()), L"there");
    ASSERT_HRESULT_SUCCEEDED(line->Move(TextUnit_Line, -1, &moved));
    EXPECT_EQ(moved, -1);
    EXPECT_EQ(readText(line.Get()), L"Hi \U0001F600\n");

    // The end of a range that grows by characters takes the emoji whole.
    const Microsoft::WRL::ComPtr<ITextRangeProvider> characters = getDocument(text.Get());
    ASSERT_HRESULT_SUCCEEDED(characters->ExpandToEnclosingUnit(TextUnit_Character));
    EXPECT_EQ(readText(characters.Get()), L"H");
    ASSERT_HRESULT_SUCCEEDED(characters->MoveEndpointByUnit(TextPatternRangeEndpoint_End, TextUnit_Character, 3, &moved));
    EXPECT_EQ(moved, 3);
    EXPECT_EQ(readText(characters.Get()), L"Hi \U0001F600");

    int order = 0;
    ASSERT_HRESULT_SUCCEEDED(characters->CompareEndpoints(TextPatternRangeEndpoint_End, readSelection(text.Get()).Get(), TextPatternRangeEndpoint_End, &order));
    EXPECT_EQ(order, 0);
    ASSERT_HRESULT_SUCCEEDED(characters->CompareEndpoints(TextPatternRangeEndpoint_Start, line.Get(), TextPatternRangeEndpoint_End, &order));
    EXPECT_LT(order, 0);
}

// Selecting a range asks the UI to select its characters, and setting the value replaces every character of the field, which only a field that takes them allows.
TEST_F(WindowsAccessibilityTest, ReportsTheSelectionAndTheTextThatAScreenReaderSets) {
    show({makeField(static_cast<std::uint8_t>(platform::AccessibilityElement::Focus | platform::AccessibilityElement::SetSelection | platform::AccessibilityElement::ReplaceText))}, 7);
    const Microsoft::WRL::ComPtr<ITextProvider> text = getPattern<ITextProvider>(7, UIA_TextPatternId);
    const Microsoft::WRL::ComPtr<IValueProvider> value = getPattern<IValueProvider>(7, UIA_ValuePatternId);
    ASSERT_TRUE(text);
    ASSERT_TRUE(value);
    const Microsoft::WRL::ComPtr<ITextRangeProvider> line = getDocument(text.Get());
    ASSERT_HRESULT_SUCCEEDED(line->ExpandToEnclosingUnit(TextUnit_Line));
    int moved = 0;
    ASSERT_HRESULT_SUCCEEDED(line->Move(TextUnit_Line, 1, &moved));
    EXPECT_HRESULT_SUCCEEDED(line->Select());
    EXPECT_HRESULT_SUCCEEDED(value->SetValue(L"Ana"));
    BOOL readOnly = TRUE;
    ASSERT_HRESULT_SUCCEEDED(value->get_IsReadOnly(&readOnly));
    EXPECT_EQ(readOnly, FALSE);

    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[0].element, 7U);
    EXPECT_EQ(requests[0].action, platform::AccessibilityElement::SetSelection);
    EXPECT_EQ(requests[0].selectionStart, 5U);
    EXPECT_EQ(requests[0].selectionEnd, 10U);
    EXPECT_EQ(requests[1].action, platform::AccessibilityElement::ReplaceText);
    EXPECT_EQ(requests[1].selectionStart, 0U);
    EXPECT_EQ(requests[1].selectionEnd, 10U);
    EXPECT_EQ(requests[1].text, "Ana");

    show({makeField(static_cast<std::uint8_t>(platform::AccessibilityElement::Focus))}, 7);
    EXPECT_EQ(line->Select(), static_cast<HRESULT>(UIA_E_INVALIDOPERATION));
    EXPECT_EQ(value->SetValue(L"Bo"), static_cast<HRESULT>(UIA_E_INVALIDOPERATION));
    ASSERT_HRESULT_SUCCEEDED(value->get_IsReadOnly(&readOnly));
    EXPECT_EQ(readOnly, TRUE);
    EXPECT_EQ(requests.size(), 2U);
}

// A live element is a live region of UI Automation with its live setting, and every other element is off.
TEST_F(WindowsAccessibilityTest, GivesALiveElementItsLiveSetting) {
    show(
        {
            {.id = 1, .role = Role::Text, .label = "Score", .value = "10", .live = platform::AccessibilityElement::Live::Polite},
            {.id = 2, .role = Role::Alert, .label = "Saved", .live = platform::AccessibilityElement::Live::Assertive},
            {.id = 3, .role = Role::Heading, .label = "Level 1"},
        },
        0);

    const std::vector<std::pair<std::uint64_t, LiveSetting>> expected{{1, LiveSetting::Polite}, {2, LiveSetting::Assertive}, {3, LiveSetting::Off}};
    for (const auto& [id, setting] : expected) {
        VARIANT live{};
        ASSERT_HRESULT_SUCCEEDED(getElement(id)->GetPropertyValue(UIA_LiveSettingPropertyId, &live));
        EXPECT_EQ(live.vt, static_cast<VARTYPE>(VT_I4));
        EXPECT_EQ(live.lVal, static_cast<LONG>(setting));
    }
}

// An area tells how far its content stands and how much of it shows along the axis that it scrolls along, takes a page toward each end that the content goes on to, and an item inside it comes into view and tells its place among all the items of the list.
TEST_F(WindowsAccessibilityTest, ScrollsAnAreaAndPlacesItsItems) {
    constexpr std::uint16_t kPages = platform::AccessibilityElement::ScrollForward;
    show({{.id = 1, .role = Role::ScrollArea, .label = "Songs", .actions = kPages, .itemCount = 200, .scrollPosition = 0.0F, .scrollShown = 0.25F}, {.id = 2, .parent = 1, .role = Role::Text, .label = "Third", .actions = platform::AccessibilityElement::ScrollIntoView, .itemPlace = 3}}, 0);

    const Microsoft::WRL::ComPtr<IScrollProvider> area = getPattern<IScrollProvider>(1, UIA_ScrollPatternId);
    ASSERT_NE(area, nullptr);
    double percent = 0.0;
    ASSERT_HRESULT_SUCCEEDED(area->get_VerticalScrollPercent(&percent));
    EXPECT_DOUBLE_EQ(percent, 0.0);
    ASSERT_HRESULT_SUCCEEDED(area->get_HorizontalScrollPercent(&percent));
    EXPECT_DOUBLE_EQ(percent, UIA_ScrollPatternNoScroll);
    ASSERT_HRESULT_SUCCEEDED(area->get_VerticalViewSize(&percent));
    EXPECT_DOUBLE_EQ(percent, 25.0);
    ASSERT_HRESULT_SUCCEEDED(area->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeIncrement));
    EXPECT_EQ(area->Scroll(ScrollAmount_NoAmount, ScrollAmount_LargeDecrement), static_cast<HRESULT>(UIA_E_INVALIDOPERATION));
    EXPECT_EQ(area->Scroll(ScrollAmount_LargeIncrement, ScrollAmount_NoAmount), static_cast<HRESULT>(UIA_E_INVALIDOPERATION));

    const Microsoft::WRL::ComPtr<IScrollItemProvider> item = getPattern<IScrollItemProvider>(2, UIA_ScrollItemPatternId);
    ASSERT_NE(item, nullptr);
    ASSERT_HRESULT_SUCCEEDED(item->ScrollIntoView());
    ASSERT_EQ(requests.size(), 2U);
    EXPECT_EQ(requests[0].action, platform::AccessibilityElement::ScrollForward);
    EXPECT_EQ(requests[1].action, platform::AccessibilityElement::ScrollIntoView);

    for (const auto& [property, number] : {std::pair{UIA_PositionInSetPropertyId, 3L}, std::pair{UIA_SizeOfSetPropertyId, 200L}}) {
        VARIANT value{};
        ASSERT_HRESULT_SUCCEEDED(getElement(2)->GetPropertyValue(property, &value));
        EXPECT_EQ(value.vt, static_cast<VARTYPE>(VT_I4));
        EXPECT_EQ(value.lVal, number);
    }
}

} // namespace haylen::platform::windows
