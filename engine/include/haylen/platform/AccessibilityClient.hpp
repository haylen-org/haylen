// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `ffb20d48a5781d72f342548cf0c39559d4cf6e4649bce872b65c8f7ee6dbdf1c`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Accessibility`, which calls the table of its provider. The screen reader of the platform, which reads the tree of accessible elements of the interface of the app and says its announcements. The engine hands the platform the elements that changed since the last update, each known by an id that stays the same while it lives, and the platform reports the actions of the reader to the engine.
class AccessibilityClient final {
  public:
    // What an element is to a screen reader.
    enum class Role : std::uint32_t {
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

    // A state of an element, which is the bit `1 << value` of the field `states` of the element.
    enum class State : std::uint32_t {
        Disabled,
        Checked,
        Selected,
        Focused,
        Expanded,
        Busy,
        Modal,
        ClipsChildren,
        Sideways,
        Mirrored,
    };

    // An action that a screen reader can take on an element, which is the bit `1 << value` of the field `actions` of the element.
    enum class Action : std::uint32_t {
        Focus,
        Activate,
        Increment,
        Decrement,
        SetSelection,
        ReplaceText,
        LongPress,
        ScrollIntoView,
        ScrollForward,
        ScrollBackward,
        Dismiss,
    };

    // How a screen reader tells the person a change of an element or an announcement, as the live regions of the platforms do.
    enum class Live : std::uint32_t {
        Off,
        Polite,
        Assertive,
    };

    // An element of the interface as a screen reader sees it, which an update hands over whole.
    struct Element {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_ACCESSIBILITY_ELEMENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Accessibility.Element";

        std::uint64_t id{};
        std::uint64_t parent{};
        std::uint32_t order{};
        haylen::math::Rect2D bounds{};
        haylen::math::Vec2 offset{};
        AccessibilityClient::Role role{};
        std::string_view roleDescription{};
        std::string_view label{};
        std::string_view value{};
        std::string_view hint{};
        std::string_view longPressName{};
        std::uint32_t states{};
        std::uint32_t actions{};
        AccessibilityClient::Live live{};
        std::uint64_t nativeView{};
        std::span<const uint32_t> graphemes{};
        std::span<const uint32_t> wordStarts{};
        std::span<const uint32_t> lineStarts{};
        std::uint32_t selectionStart{};
        std::uint32_t selectionEnd{};
        std::uint32_t itemCount{};
        std::uint32_t itemPlace{};
        std::string_view itemsShown{};
        float scrollPosition{};
        float scrollShown{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAccessibilityElement toC(const Element& value) noexcept {
            HaylenPlatformAccessibilityElement result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.parent = value.parent;
            result.order = value.order;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.offset = haylen::core::ContractValues::toC(value.offset);
            result.role = static_cast<std::uint32_t>(value.role);
            result.roleDescription = haylen::core::ContractValues::toC(value.roleDescription);
            result.label = haylen::core::ContractValues::toC(value.label);
            result.value = haylen::core::ContractValues::toC(value.value);
            result.hint = haylen::core::ContractValues::toC(value.hint);
            result.longPressName = haylen::core::ContractValues::toC(value.longPressName);
            result.states = value.states;
            result.actions = value.actions;
            result.live = static_cast<std::uint32_t>(value.live);
            result.nativeView = value.nativeView;
            result.graphemes = value.graphemes.data();
            result.graphemesCount = value.graphemes.size();
            result.wordStarts = value.wordStarts.data();
            result.wordStartsCount = value.wordStarts.size();
            result.lineStarts = value.lineStarts.data();
            result.lineStartsCount = value.lineStarts.size();
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.itemCount = value.itemCount;
            result.itemPlace = value.itemPlace;
            result.itemsShown = haylen::core::ContractValues::toC(value.itemsShown);
            result.scrollPosition = value.scrollPosition;
            result.scrollShown = value.scrollShown;
            return result;
        }
        [[nodiscard]] static Element fromC(const HaylenPlatformAccessibilityElement& value) noexcept {
            Element result;
            result.id = value.id;
            result.parent = value.parent;
            result.order = value.order;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.offset = haylen::core::ContractValues::fromC(value.offset);
            result.role = static_cast<AccessibilityClient::Role>(value.role);
            result.roleDescription = haylen::core::ContractValues::fromC(value.roleDescription);
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.hint = haylen::core::ContractValues::fromC(value.hint);
            result.longPressName = haylen::core::ContractValues::fromC(value.longPressName);
            result.states = value.states;
            result.actions = value.actions;
            result.live = static_cast<AccessibilityClient::Live>(value.live);
            result.nativeView = value.nativeView;
            result.graphemes = value.graphemesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.graphemes, value.graphemesCount);
            result.wordStarts = value.wordStartsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.wordStarts, value.wordStartsCount);
            result.lineStarts = value.lineStartsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(value.lineStarts, value.lineStartsCount);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.itemCount = value.itemCount;
            result.itemPlace = value.itemPlace;
            result.itemsShown = haylen::core::ContractValues::fromC(value.itemsShown);
            result.scrollPosition = value.scrollPosition;
            result.scrollShown = value.scrollShown;
            result.next = value.header.next;
            return result;
        }
    };

    // The elements of the tree of the window of the app or of an output that changed since the last update of that tree.
    struct Update {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_ACCESSIBILITY_UPDATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Accessibility.Update";

        std::uint32_t output{};
        std::span<const HaylenPlatformAccessibilityElement> elements{};
        std::span<const uint64_t> removed{};
        bool replaces{};
        std::uint64_t focused{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAccessibilityUpdate toC(const Update& value) noexcept {
            HaylenPlatformAccessibilityUpdate result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.output = value.output;
            result.elements = value.elements.data();
            result.elementsCount = value.elements.size();
            result.removed = value.removed.data();
            result.removedCount = value.removed.size();
            result.replaces = value.replaces;
            result.focused = value.focused;
            return result;
        }
        [[nodiscard]] static Update fromC(const HaylenPlatformAccessibilityUpdate& value) noexcept {
            Update result;
            result.output = value.output;
            result.elements = value.elementsCount == 0 ? std::span<const HaylenPlatformAccessibilityElement>() : std::span<const HaylenPlatformAccessibilityElement>(value.elements, value.elementsCount);
            result.removed = value.removedCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(value.removed, value.removedCount);
            result.replaces = value.replaces;
            result.focused = value.focused;
            result.next = value.header.next;
            return result;
        }
    };

    // The mirror of the elements of the outputs in the window of the app.
    struct OutputMirror {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_ACCESSIBILITY_OUTPUT_MIRROR_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Accessibility.OutputMirror";

        bool enabled{};
        std::string_view label{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformAccessibilityOutputMirror toC(const OutputMirror& value) noexcept {
            HaylenPlatformAccessibilityOutputMirror result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.enabled = value.enabled;
            result.label = haylen::core::ContractValues::toC(value.label);
            return result;
        }
        [[nodiscard]] static OutputMirror fromC(const HaylenPlatformAccessibilityOutputMirror& value) noexcept {
            OutputMirror result;
            result.enabled = value.enabled;
            result.label = haylen::core::ContractValues::fromC(value.label);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Accessibility";
    static constexpr std::string_view kAbsent = "This platform has no screen reader that apps reach, so the engine builds no tree of accessible elements.";

    AccessibilityClient() = default;
    explicit AccessibilityClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformAccessibilityTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool isWanted(std::uint32_t output) const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isWanted(self, output);
    }

    void update(const AccessibilityClient::Update& update) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformAccessibilityUpdate updateValue = AccessibilityClient::Update::toC(update);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &updateValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void announce(std::string_view text, AccessibilityClient::Live live) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->announce(self, haylen::core::ContractValues::toC(text), static_cast<std::uint32_t>(live));
    }

    void setOutputMirror(const AccessibilityClient::OutputMirror& mirror) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformAccessibilityOutputMirror mirrorValue = AccessibilityClient::OutputMirror::toC(mirror);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setOutputMirror(self, &mirrorValue, failure.getError());
        failure.check(code, kName, "setOutputMirror");
    }

  private:
    const HaylenPlatformAccessibilityTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::AccessibilityClient::Role> : EnumTable<haylen::platform::AccessibilityClient::Role> {
    static constexpr std::array<Entry, 23> kNames{{{"group", Value::Group}, {"text", Value::Text}, {"heading", Value::Heading}, {"image", Value::Image}, {"button", Value::Button}, {"checkBox", Value::CheckBox}, {"switch", Value::Switch}, {"radioGroup", Value::RadioGroup}, {"radioButton", Value::RadioButton}, {"tabList", Value::TabList}, {"tab", Value::Tab}, {"slider", Value::Slider}, {"textField", Value::TextField}, {"comboBox", Value::ComboBox}, {"progressBar", Value::ProgressBar}, {"list", Value::List}, {"menu", Value::Menu}, {"menuItem", Value::MenuItem}, {"scrollArea", Value::ScrollArea}, {"link", Value::Link}, {"dialog", Value::Dialog}, {"alert", Value::Alert}, {"playArea", Value::PlayArea}}};
};

template <> struct EnumNames<haylen::platform::AccessibilityClient::State> : EnumTable<haylen::platform::AccessibilityClient::State> {
    static constexpr std::array<Entry, 10> kNames{{{"disabled", Value::Disabled}, {"checked", Value::Checked}, {"selected", Value::Selected}, {"focused", Value::Focused}, {"expanded", Value::Expanded}, {"busy", Value::Busy}, {"modal", Value::Modal}, {"clipsChildren", Value::ClipsChildren}, {"sideways", Value::Sideways}, {"mirrored", Value::Mirrored}}};
};

template <> struct EnumNames<haylen::platform::AccessibilityClient::Action> : EnumTable<haylen::platform::AccessibilityClient::Action> {
    static constexpr std::array<Entry, 11> kNames{{{"focus", Value::Focus}, {"activate", Value::Activate}, {"increment", Value::Increment}, {"decrement", Value::Decrement}, {"setSelection", Value::SetSelection}, {"replaceText", Value::ReplaceText}, {"longPress", Value::LongPress}, {"scrollIntoView", Value::ScrollIntoView}, {"scrollForward", Value::ScrollForward}, {"scrollBackward", Value::ScrollBackward}, {"dismiss", Value::Dismiss}}};
};

template <> struct EnumNames<haylen::platform::AccessibilityClient::Live> : EnumTable<haylen::platform::AccessibilityClient::Live> {
    static constexpr std::array<Entry, 3> kNames{{{"off", Value::Off}, {"polite", Value::Polite}, {"assertive", Value::Assertive}}};
};

} // namespace haylen::core
