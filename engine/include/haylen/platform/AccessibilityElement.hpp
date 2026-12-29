#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// An element of the interface as a screen reader sees it: what it is, what it says, the state it is in and what the reader can do with it. Elements form a tree through the id of their parent, where 0 is the root, and come in the order a reader moves through them.
struct AccessibilityElement {
    enum class Role : std::uint8_t {
        Group,
        Text,
        Heading,
        Image,
        Button,
        CheckBox,
        Switch,
        RadioGroup,
        RadioButton,
        TabList,
        Tab,
        Slider,
        TextField,
        ComboBox,
        ProgressBar,
        List,
        Menu,
        MenuItem,
        ScrollArea,
        Link,
        Dialog,
        Alert,
        PlayArea,
    };

    // The states and the actions are bits that combine.
    enum State : std::uint16_t {
        Disabled = 1U << 0U,
        Checked = 1U << 1U,
        Selected = 1U << 2U,
        Focused = 1U << 3U,
        Expanded = 1U << 4U,
        Busy = 1U << 5U,
        ClipsChildren = 1U << 7U,
        Sideways = 1U << 8U,
        Mirrored = 1U << 9U,
    };

    // Selecting a part of the text of a field, or moving its caret, and replacing its text take the selection and the text of `Accessibility::Request`. An area scrolls by a page, and scrolling into view moves every area around the element until the element shows.
    enum Action : std::uint16_t {
        Focus = 1U << 0U,
        Activate = 1U << 1U,
        Increment = 1U << 2U,
        Decrement = 1U << 3U,
        SetSelection = 1U << 4U,
        ReplaceText = 1U << 5U,
        LongPress = 1U << 6U,
        ScrollIntoView = 1U << 7U,
        ScrollForward = 1U << 8U,
        ScrollBackward = 1U << 9U,
    };

    // How the reader tells the person a change of the label or the value of the element: not until the person reaches it, after what it says now, or at once.
    enum class Live : std::uint8_t {
        Off,
        Polite,
        Assertive,
    };

    // The text of `value` as a reader moves through it: the length in bytes of each character, where a character is a letter with its marks, the characters where words and the lines as they show start, by their place among the characters, and the selection of a field, which is its caret when it selects nothing. An element without text to move through has no characters.
    struct TextRuns {
        std::vector<std::uint32_t> graphemes;
        std::vector<std::uint32_t> wordStarts;
        std::vector<std::uint32_t> lineStarts;
        std::uint32_t selectionStart = 0;
        std::uint32_t selectionEnd = 0;

        [[nodiscard]] bool operator==(const TextRuns&) const = default;
    };

    std::uint64_t id = 0;
    std::uint64_t parent = 0;

    // The part of the element that shows on the screen, in framebuffer pixels from the top left corner of the window, or from the top left corner of the content of its parent in the elements that the screen reader of a platform keeps.
    math::Rect2D bounds{};

    // The whole box of the element in framebuffer pixels from the top left corner of the window, which the elements of its ancestors that clip their children cut to the part that shows, and how far the content of the element scrolled, which moves every element under it.
    math::Rect2D box{};
    math::Vec2 offset{};

    Role role = Role::Group;

    // The name of the role that a reader says in place of the name of `role`, such as `gauge` for a slider that a plugin draws, or empty for the name of the role. The role keeps what the element does and the actions a reader offers, so an app or a plugin adds a role of its own on top of the role that behaves like it.
    std::string roleDescription{};
    std::string label;
    std::string value{};
    std::string hint{};
    std::uint16_t states = 0;
    std::uint16_t actions = 0;

    // The name of the long press in the language of the app, which a reader whose platform names no long press itself says for the action, or empty for an element without it.
    std::string longPressName{};
    Live live = Live::Off;

    // The number of the native view that the element shows, whose own elements a screen reader reaches inside the element, or 0.
    std::uint64_t nativeView = 0;
    TextRuns text{};

    // How many items a list has, also those that the tree holds no element of, with which of them show in the language of the app, such as `11 to 20 of 200`, and the place of an item in the nearest list around it, counted from 1. An element that is no list or no item has 0.
    std::uint32_t itemCount = 0;
    std::uint32_t itemPlace = 0;
    std::string itemsShown{};

    // Where the content of an area that scrolls stands, from 0 at its start to 1 at its end, and the share of the content that shows, which is 0 for an element whose content does not scroll.
    float scrollPosition = 0.0F;
    float scrollShown = 0.0F;

    [[nodiscard]] bool operator==(const AccessibilityElement&) const = default;

    [[nodiscard]] bool has(State state) const noexcept {
        return (states & state) != 0U;
    }
    [[nodiscard]] bool can(Action action) const noexcept {
        return (actions & action) != 0U;
    }
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AccessibilityElement::State> : EnumTable<haylen::platform::AccessibilityElement::State> {
    static constexpr std::array<Entry, 9> kNames{{{"disabled", Value::Disabled}, {"checked", Value::Checked}, {"selected", Value::Selected}, {"focused", Value::Focused}, {"expanded", Value::Expanded}, {"busy", Value::Busy}, {"clipsChildren", Value::ClipsChildren}, {"sideways", Value::Sideways}, {"mirrored", Value::Mirrored}}};
};

template <> struct EnumNames<haylen::platform::AccessibilityElement::Action> : EnumTable<haylen::platform::AccessibilityElement::Action> {
    static constexpr std::array<Entry, 10> kNames{{{"focus", Value::Focus}, {"activate", Value::Activate}, {"increment", Value::Increment}, {"decrement", Value::Decrement}, {"setSelection", Value::SetSelection}, {"replaceText", Value::ReplaceText}, {"longPress", Value::LongPress}, {"scrollIntoView", Value::ScrollIntoView}, {"scrollForward", Value::ScrollForward}, {"scrollBackward", Value::ScrollBackward}}};
};

template <> struct EnumNames<haylen::platform::AccessibilityElement::Live> : EnumTable<haylen::platform::AccessibilityElement::Live> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"polite", Value::Polite}, {"assertive", Value::Assertive}}};
};

template <> struct EnumNames<haylen::platform::AccessibilityElement::Role> : EnumTable<haylen::platform::AccessibilityElement::Role> {
    static constexpr std::array<Entry, 23> kNames{{
        {"group", Value::Group}, {"text", Value::Text}, {"heading", Value::Heading}, {"image", Value::Image}, {"button", Value::Button}, {"checkBox", Value::CheckBox}, {"switch", Value::Switch}, {"radioGroup", Value::RadioGroup}, {"radioButton", Value::RadioButton}, {"tabList", Value::TabList}, {"tab", Value::Tab}, {"slider", Value::Slider}, {"textField", Value::TextField}, {"comboBox", Value::ComboBox}, {"progressBar", Value::ProgressBar}, {"list", Value::List}, {"menu", Value::Menu}, {"menuItem", Value::MenuItem}, {"scrollArea", Value::ScrollArea}, {"link", Value::Link}, {"dialog", Value::Dialog}, {"alert", Value::Alert}, {"playArea", Value::PlayArea},
    }};
};

} // namespace haylen::core
