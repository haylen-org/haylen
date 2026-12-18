// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `f41a1cef6d717d7c3b1aac2d9979ea152d3a49ab3a74c1e42a04f714b091a3bd`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/AccessibilityClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.SystemState`, which calls the table of its provider. What the system tells the engine whenever it changes, which the runtime of every platform reports from any thread and the engine reads on the frame thread: the theme, the battery, the power saving mode, the thermal state, the time zone, the languages of the person and the accessibility settings, which belong to the process so every app that starts reads the last report, and the memory warnings, the links that open the app and the actions of the screen reader. The plugin of the runtime provides it.
class SystemStateClient final {
  public:
    // Whether the system shows light or dark colors.
    enum class Theme : std::uint32_t {
        Light,
        Dark,
    };

    // What the battery does.
    enum class BatteryState : std::uint32_t {
        Unknown,
        Charging,
        Discharging,
        Full,
        None,
    };

    // Whether the person turned the power saving mode of the system on.
    enum class PowerSaving : std::uint32_t {
        Unknown,
        Off,
        On,
    };

    // How hot the device runs as the system judges it, where the system slows the device down to cool it.
    enum class ThermalState : std::uint32_t {
        Unknown,
        Nominal,
        Fair,
        Serious,
        Critical,
    };

    // How short of memory the device runs.
    enum class MemoryLevel : std::uint32_t {
        Warning,
        Critical,
    };

    // A color that forced colors set, the order of the colors of `AccessibilitySettings.colors`.
    enum class ColorRole : std::uint32_t {
        Canvas,
        CanvasText,
        LinkText,
        GrayText,
        Highlight,
        HighlightText,
        ButtonFace,
        ButtonText,
    };

    // The battery of the device.
    struct Battery {
        SystemStateClient::BatteryState state{};
        bool charging{};
        bool hasLevel{};
        float level{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemStateBattery toC(const Battery& value) noexcept {
            HaylenPlatformSystemStateBattery result{};
            result.header.type = HAYLEN_PLATFORM_SYSTEM_STATE_BATTERY_TYPE;
            result.header.next = value.next;
            result.state = static_cast<std::uint32_t>(value.state);
            result.charging = value.charging;
            result.hasLevel = value.hasLevel;
            result.level = value.level;
            return result;
        }
        [[nodiscard]] static Battery fromC(const HaylenPlatformSystemStateBattery& value) noexcept {
            Battery result;
            result.state = static_cast<SystemStateClient::BatteryState>(value.state);
            result.charging = value.charging;
            result.hasLevel = value.hasLevel;
            result.level = value.level;
            result.next = value.header.next;
            return result;
        }
    };

    // The languages the person prefers.
    struct Languages {
        std::span<const HaylenString> tags{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemStateLanguages toC(const Languages& value) noexcept {
            HaylenPlatformSystemStateLanguages result{};
            result.header.type = HAYLEN_PLATFORM_SYSTEM_STATE_LANGUAGES_TYPE;
            result.header.next = value.next;
            result.tags = value.tags.data();
            result.tagsCount = value.tags.size();
            return result;
        }
        [[nodiscard]] static Languages fromC(const HaylenPlatformSystemStateLanguages& value) noexcept {
            Languages result;
            result.tags = value.tagsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.tags, value.tagsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The accessibility settings of the system, where a platform that has no such setting reports its default.
    struct AccessibilitySettings {
        float textScale{};
        std::span<const float> textSizes{};
        bool reducedMotion{};
        bool highContrast{};
        bool reducedTransparency{};
        bool screenReader{};
        std::span<const HaylenColor> colors{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemStateAccessibilitySettings toC(const AccessibilitySettings& value) noexcept {
            HaylenPlatformSystemStateAccessibilitySettings result{};
            result.header.type = HAYLEN_PLATFORM_SYSTEM_STATE_ACCESSIBILITY_SETTINGS_TYPE;
            result.header.next = value.next;
            result.textScale = value.textScale;
            result.textSizes = value.textSizes.data();
            result.textSizesCount = value.textSizes.size();
            result.reducedMotion = value.reducedMotion;
            result.highContrast = value.highContrast;
            result.reducedTransparency = value.reducedTransparency;
            result.screenReader = value.screenReader;
            result.colors = value.colors.data();
            result.colorsCount = value.colors.size();
            return result;
        }
        [[nodiscard]] static AccessibilitySettings fromC(const HaylenPlatformSystemStateAccessibilitySettings& value) noexcept {
            AccessibilitySettings result;
            result.textScale = value.textScale;
            result.textSizes = value.textSizesCount == 0 ? std::span<const float>() : std::span<const float>(value.textSizes, value.textSizesCount);
            result.reducedMotion = value.reducedMotion;
            result.highContrast = value.highContrast;
            result.reducedTransparency = value.reducedTransparency;
            result.screenReader = value.screenReader;
            result.colors = value.colorsCount == 0 ? std::span<const HaylenColor>() : std::span<const HaylenColor>(value.colors, value.colorsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An action of the screen reader on an element of the tree that the service `Accessibility` took.
    struct AccessibilityAction {
        std::uint64_t element{};
        AccessibilityClient::Action action{};
        std::uint32_t selectionStart{};
        std::uint32_t selectionEnd{};
        std::string_view text{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemStateAccessibilityAction toC(const AccessibilityAction& value) noexcept {
            HaylenPlatformSystemStateAccessibilityAction result{};
            result.header.type = HAYLEN_PLATFORM_SYSTEM_STATE_ACCESSIBILITY_ACTION_TYPE;
            result.header.next = value.next;
            result.element = value.element;
            result.action = static_cast<std::uint32_t>(value.action);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.text = core::ContractValues::toC(value.text);
            return result;
        }
        [[nodiscard]] static AccessibilityAction fromC(const HaylenPlatformSystemStateAccessibilityAction& value) noexcept {
            AccessibilityAction result;
            result.element = value.element;
            result.action = static_cast<AccessibilityClient::Action>(value.action);
            result.selectionStart = value.selectionStart;
            result.selectionEnd = value.selectionEnd;
            result.text = core::ContractValues::fromC(value.text);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.SystemState";

    SystemStateClient() = default;
    explicit SystemStateClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSystemStateTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setTheme(SystemStateClient::Theme theme) const noexcept {
        table->setTheme(self, static_cast<std::uint32_t>(theme));
    }

    void setBattery(const SystemStateClient::Battery& battery) const {
        const HaylenPlatformSystemStateBattery batteryValue = SystemStateClient::Battery::toC(battery);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setBattery(self, &batteryValue, failure.getError());
        failure.check(code, kName, "setBattery");
    }

    void setPowerSaving(SystemStateClient::PowerSaving mode) const noexcept {
        table->setPowerSaving(self, static_cast<std::uint32_t>(mode));
    }

    void setThermalState(SystemStateClient::ThermalState state) const noexcept {
        table->setThermalState(self, static_cast<std::uint32_t>(state));
    }

    void setTimeZone(std::string_view zone) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTimeZone(self, core::ContractValues::toC(zone), failure.getError());
        failure.check(code, kName, "setTimeZone");
    }

    void setLanguages(const SystemStateClient::Languages& languages) const {
        const HaylenPlatformSystemStateLanguages languagesValue = SystemStateClient::Languages::toC(languages);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setLanguages(self, &languagesValue, failure.getError());
        failure.check(code, kName, "setLanguages");
    }

    void setAccessibilitySettings(const SystemStateClient::AccessibilitySettings& settings) const {
        const HaylenPlatformSystemStateAccessibilitySettings settingsValue = SystemStateClient::AccessibilitySettings::toC(settings);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->setAccessibilitySettings(self, &settingsValue, failure.getError());
        failure.check(code, kName, "setAccessibilitySettings");
    }

    void raiseMemoryWarning(SystemStateClient::MemoryLevel level) const noexcept {
        table->raiseMemoryWarning(self, static_cast<std::uint32_t>(level));
    }

    void receiveLink(std::string_view url) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->receiveLink(self, core::ContractValues::toC(url), failure.getError());
        failure.check(code, kName, "receiveLink");
    }

    void performAccessibility(const SystemStateClient::AccessibilityAction& action) const {
        const HaylenPlatformSystemStateAccessibilityAction actionValue = SystemStateClient::AccessibilityAction::toC(action);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->performAccessibility(self, &actionValue, failure.getError());
        failure.check(code, kName, "performAccessibility");
    }

    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return table->getRevision(self);
    }

    [[nodiscard]] SystemStateClient::Theme getTheme() const noexcept {
        return static_cast<SystemStateClient::Theme>(table->getTheme(self));
    }

    [[nodiscard]] SystemStateClient::Battery getBattery() const noexcept {
        HaylenPlatformSystemStateBattery result{};
        table->getBattery(self, &result);
        return SystemStateClient::Battery::fromC(result);
    }

    [[nodiscard]] SystemStateClient::PowerSaving getPowerSaving() const noexcept {
        return static_cast<SystemStateClient::PowerSaving>(table->getPowerSaving(self));
    }

    [[nodiscard]] SystemStateClient::ThermalState getThermalState() const noexcept {
        return static_cast<SystemStateClient::ThermalState>(table->getThermalState(self));
    }

    [[nodiscard]] std::string_view getTimeZone() const {
        HaylenString result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTimeZone(self, &result, failure.getError());
        failure.check(code, kName, "getTimeZone");
        return core::ContractValues::fromC(result);
    }

    [[nodiscard]] SystemStateClient::Languages getLanguages() const {
        HaylenPlatformSystemStateLanguages result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getLanguages(self, &result, failure.getError());
        failure.check(code, kName, "getLanguages");
        return SystemStateClient::Languages::fromC(result);
    }

    [[nodiscard]] SystemStateClient::AccessibilitySettings getAccessibilitySettings() const {
        HaylenPlatformSystemStateAccessibilitySettings result{};
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->getAccessibilitySettings(self, &result, failure.getError());
        failure.check(code, kName, "getAccessibilitySettings");
        return SystemStateClient::AccessibilitySettings::fromC(result);
    }

  private:
    const HaylenPlatformSystemStateTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::SystemStateClient::Theme> {
    using Value = haylen::platform::SystemStateClient::Theme;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"light", Value::Light}, {"dark", Value::Dark}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::SystemStateClient::BatteryState> {
    using Value = haylen::platform::SystemStateClient::BatteryState;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"unknown", Value::Unknown}, {"charging", Value::Charging}, {"discharging", Value::Discharging}, {"full", Value::Full}, {"none", Value::None}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::SystemStateClient::PowerSaving> {
    using Value = haylen::platform::SystemStateClient::PowerSaving;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"unknown", Value::Unknown}, {"off", Value::Off}, {"on", Value::On}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::SystemStateClient::ThermalState> {
    using Value = haylen::platform::SystemStateClient::ThermalState;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"unknown", Value::Unknown}, {"nominal", Value::Nominal}, {"fair", Value::Fair}, {"serious", Value::Serious}, {"critical", Value::Critical}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::SystemStateClient::MemoryLevel> {
    using Value = haylen::platform::SystemStateClient::MemoryLevel;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"warning", Value::Warning}, {"critical", Value::Critical}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::SystemStateClient::ColorRole> {
    using Value = haylen::platform::SystemStateClient::ColorRole;

    static constexpr std::array<std::pair<std::string_view, Value>, 8> kNames{{{"canvas", Value::Canvas}, {"canvasText", Value::CanvasText}, {"linkText", Value::LinkText}, {"grayText", Value::GrayText}, {"highlight", Value::Highlight}, {"highlightText", Value::HighlightText}, {"buttonFace", Value::ButtonFace}, {"buttonText", Value::ButtonText}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
