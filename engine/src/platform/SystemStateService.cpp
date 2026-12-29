#include "platform/SystemStateService.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <tuple>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/localization/LanguageTag.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "platform/SystemValue.hpp"

namespace haylen::platform {

template <typename T> void SystemStateService::change(T& current, T value) {
    const std::scoped_lock lock(mutex);
    if (current == value) {
        return;
    }

    current = std::move(value);
    ++revision;
}

void SystemStateService::reportTheme(Theme value) {
    change(theme, value);
}

void SystemStateService::reportBattery(const Battery& value) {
    change(battery, value);
}

void SystemStateService::reportPowerSaving(std::optional<bool> value) {
    change(powerSaving, value);
}

void SystemStateService::reportThermalState(ThermalState value) {
    change(thermalState, value);
}

void SystemStateService::reportTimeZone(std::string value) {
    change(timeZone, std::move(value));
}

void SystemStateService::reportLanguages(std::span<const std::string> value) {
    std::vector<std::string> tags;
    for (const std::string& reported : value) {
        std::optional<std::string> canonical = localization::LanguageTag::parse(reported);
        if (!canonical) {
            core::Log::warning("The system prefers the language \"{}\", which is no language tag, so the engine leaves it out.", reported);
            continue;
        }

        if (std::ranges::find(tags, *canonical) == tags.end()) {
            tags.push_back(std::move(*canonical));
        }
    }

    change(languages, std::move(tags));
}

void SystemStateService::reportAccessibilitySettings(const AccessibilitySettings& value) {
    change(accessibility, value);
}

void SystemStateService::reportMemoryWarning(Event::MemoryLevel level) noexcept {
    memoryWarning.raise(level);
}

void SystemStateService::reportLink(std::string url) {
    links.receive(std::move(url));
}

void SystemStateService::reportFileDrop(FileDropRelay::Drop drop) {
    reportFiles({.kind = FileDropRelay::News::Kind::Dropped, .drop = std::move(drop)});
}

void SystemStateService::reportFileDrag(math::Vec2 position) {
    reportFiles({.kind = FileDropRelay::News::Kind::Moved, .drop = {.paths = {}, .position = position}});
}

void SystemStateService::reportFileDragLeft() {
    reportFiles({.kind = FileDropRelay::News::Kind::Left, .drop = {}});
}

void SystemStateService::reportFiles(FileDropRelay::News news) {
    fileDrops.receive(std::move(news));
}

void SystemStateService::reportAccessibilityAction(const Accessibility::Request& request) {
    accessibilityRelay.perform(request);
}

void SystemStateService::setTheme(SystemStateClient::Theme value) noexcept {
    change(theme, fromContract(value));
}

void SystemStateService::setBattery(const SystemStateClient::Battery& value) {
    reportBattery(fromContract(value));
}

void SystemStateService::setPowerSaving(SystemStateClient::PowerSaving mode) noexcept {
    change(powerSaving, fromContract(mode));
}

void SystemStateService::setThermalState(SystemStateClient::ThermalState state) noexcept {
    change(thermalState, fromContract(state));
}

void SystemStateService::setTimeZone(std::string_view zone) {
    reportTimeZone(std::string(zone));
}

void SystemStateService::setLanguages(const SystemStateClient::Languages& value) {
    std::vector<std::string> tags;
    tags.reserve(value.tags.size());
    for (const HaylenString tag : value.tags) {
        tags.emplace_back(core::ContractValues::fromC(tag));
    }

    reportLanguages(tags);
}

void SystemStateService::setAccessibilitySettings(const SystemStateClient::AccessibilitySettings& settings) {
    reportAccessibilitySettings(fromContract(settings));
}

void SystemStateService::raiseMemoryWarning(SystemStateClient::MemoryLevel level) noexcept {
    static_assert(static_cast<int>(SystemStateClient::MemoryLevel::Critical) == static_cast<int>(Event::MemoryLevel::Critical));
    reportMemoryWarning(static_cast<Event::MemoryLevel>(level));
}

void SystemStateService::receiveLink(std::string_view url) {
    reportLink(std::string(url));
}

void SystemStateService::moveFileDrag(math::Vec2 position) {
    reportFileDrag(position);
}

void SystemStateService::leaveFileDrag() {
    reportFileDragLeft();
}

void SystemStateService::receiveFileDrop(const SystemStateClient::FileDrop& drop) {
    if (drop.paths.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A drop of files needs the path of at least one file.");
    }

    std::vector<std::string> paths;
    paths.reserve(drop.paths.size());
    for (const HaylenString path : drop.paths) {
        paths.emplace_back(core::ContractValues::fromC(path));
    }

    reportFileDrop({.paths = std::move(paths), .position = drop.position});
}

// The interface of the engine takes the actions that focus, activate, press long, increment, decrement and scroll an element and that select or replace the text of a field, as the screen readers of the engine hand over.
void SystemStateService::performAccessibility(const SystemStateClient::AccessibilityAction& action) {
    using Action = AccessibilityClient::Action;
    AccessibilityElement::Action taken = AccessibilityElement::Activate;
    switch (action.action) {
    case Action::Focus:
        taken = AccessibilityElement::Focus;
        break;
    case Action::Activate:
        taken = AccessibilityElement::Activate;
        break;
    case Action::Increment:
        taken = AccessibilityElement::Increment;
        break;
    case Action::Decrement:
        taken = AccessibilityElement::Decrement;
        break;
    case Action::SetSelection:
        taken = AccessibilityElement::SetSelection;
        break;
    case Action::ReplaceText:
        taken = AccessibilityElement::ReplaceText;
        break;
    case Action::LongPress:
        taken = AccessibilityElement::LongPress;
        break;
    case Action::ScrollIntoView:
        taken = AccessibilityElement::ScrollIntoView;
        break;
    case Action::ScrollForward:
        taken = AccessibilityElement::ScrollForward;
        break;
    case Action::ScrollBackward:
        taken = AccessibilityElement::ScrollBackward;
        break;
    default:
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The interface of the engine takes no action of a screen reader that dismisses an element.");
    }

    if (action.selectionStart > action.selectionEnd) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The selection of an action of a screen reader starts after it ends.");
    }

    reportAccessibilityAction({.element = action.element, .action = taken, .selectionStart = action.selectionStart, .selectionEnd = action.selectionEnd, .text = std::string(action.text)});
}

std::uint64_t SystemStateService::getRevision() noexcept {
    const std::scoped_lock lock(mutex);
    return revision;
}

SystemStateClient::Theme SystemStateService::getTheme() noexcept {
    const std::scoped_lock lock(mutex);
    return static_cast<SystemStateClient::Theme>(theme);
}

SystemStateClient::Battery SystemStateService::getBattery() noexcept {
    const std::scoped_lock lock(mutex);
    return {.state = static_cast<SystemStateClient::BatteryState>(battery.state), .charging = battery.charging, .hasLevel = battery.level.has_value(), .level = battery.level.value_or(0.0F)};
}

SystemStateClient::PowerSaving SystemStateService::getPowerSaving() noexcept {
    const std::scoped_lock lock(mutex);
    if (!powerSaving) {
        return SystemStateClient::PowerSaving::Unknown;
    }

    return *powerSaving ? SystemStateClient::PowerSaving::On : SystemStateClient::PowerSaving::Off;
}

SystemStateClient::ThermalState SystemStateService::getThermalState() noexcept {
    const std::scoped_lock lock(mutex);
    return static_cast<SystemStateClient::ThermalState>(thermalState);
}

std::string_view SystemStateService::getTimeZone() {
    const std::scoped_lock lock(mutex);
    readZone = timeZone;
    return readZone;
}

SystemStateClient::Languages SystemStateService::getLanguages() {
    {
        const std::scoped_lock lock(mutex);
        readLanguages = languages;
    }

    readTags.clear();
    for (const std::string& tag : readLanguages) {
        readTags.push_back(core::ContractValues::toC(tag));
    }

    return {.tags = readTags};
}

// The sizes run family by family, each through the sample sizes of the text curve, and the forced colors run in the order of their roles.
SystemStateClient::AccessibilitySettings SystemStateService::getAccessibilitySettings() {
    static_assert(static_cast<int>(SystemStateClient::ColorRole::ButtonText) == static_cast<int>(SystemColors::Role::ButtonText) && SystemColors::kRoleCount == 8);
    AccessibilitySettings settings;
    {
        const std::scoped_lock lock(mutex);
        settings = accessibility;
    }

    readSizes.clear();
    for (std::size_t family = 0; family < TextCurve::kFamilyCount; ++family) {
        for (std::size_t sample = 0; sample < TextCurve::kSampleSizes.size(); ++sample) {
            readSizes.push_back(settings.textCurve.getSize(static_cast<TextCurve::Family>(family), sample));
        }
    }

    readColors.clear();
    if (settings.forcedColors) {
        for (std::size_t role = 0; role < SystemColors::kRoleCount; ++role) {
            readColors.push_back(core::ContractValues::toC(settings.forcedColors->get(static_cast<SystemColors::Role>(role))));
        }
    }

    return {.textScale = settings.textScale, .textSizes = readSizes, .reducedMotion = settings.reducedMotion, .highContrast = settings.highContrast, .reducedTransparency = settings.reducedTransparency, .screenReader = settings.screenReader, .colors = readColors, .doubleClickInterval = settings.doubleClickInterval, .doubleTapInterval = settings.doubleTapInterval, .longPressDuration = settings.longPressDuration};
}

Theme SystemStateService::fromContract(SystemStateClient::Theme value) noexcept {
    // The enums of the contract list their values in the order of the enums of the engine.
    static_assert(static_cast<int>(SystemStateClient::Theme::Dark) == static_cast<int>(Theme::Dark));
    return static_cast<Theme>(value);
}

Battery SystemStateService::fromContract(const SystemStateClient::Battery& value) noexcept {
    static_assert(static_cast<int>(SystemStateClient::BatteryState::None) == static_cast<int>(Battery::State::None) && static_cast<int>(SystemStateClient::BatteryState::Full) == static_cast<int>(Battery::State::Full) && static_cast<int>(SystemStateClient::BatteryState::Charging) == static_cast<int>(Battery::State::Charging));
    Battery result{.charging = value.charging, .state = static_cast<Battery::State>(value.state)};
    if (value.hasLevel) {
        result.level = value.level;
    }

    return result;
}

std::optional<bool> SystemStateService::fromContract(SystemStateClient::PowerSaving value) noexcept {
    if (value == SystemStateClient::PowerSaving::Unknown) {
        return std::nullopt;
    }

    return value == SystemStateClient::PowerSaving::On;
}

ThermalState SystemStateService::fromContract(SystemStateClient::ThermalState value) noexcept {
    static_assert(static_cast<int>(SystemStateClient::ThermalState::Critical) == static_cast<int>(ThermalState::Critical) && static_cast<int>(SystemStateClient::ThermalState::Nominal) == static_cast<int>(ThermalState::Nominal));
    return static_cast<ThermalState>(value);
}

// A list of sizes or colors holds all of its values or none, where no size means text that grows by the text scale alike and no color means forced colors that are off.
AccessibilitySettings SystemStateService::fromContract(const SystemStateClient::AccessibilitySettings& value) {
    const std::size_t sampleCount = TextCurve::kSampleSizes.size();
    if (!value.textSizes.empty() && value.textSizes.size() != TextCurve::kFamilyCount * sampleCount) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The accessibility settings need a size for every sample size of every family of text, or no size.");
    }

    if (!value.colors.empty() && value.colors.size() != SystemColors::kRoleCount) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The accessibility settings need a color for every role of the forced colors, or no color.");
    }

    AccessibilitySettings result{.textScale = value.textScale, .textCurve = TextCurve::uniform(value.textScale), .reducedMotion = value.reducedMotion, .highContrast = value.highContrast, .reducedTransparency = value.reducedTransparency, .screenReader = value.screenReader};
    for (std::size_t index = 0; index < value.textSizes.size(); ++index) {
        result.textCurve.setSize(static_cast<TextCurve::Family>(index / sampleCount), index % sampleCount, value.textSizes[index]);
    }

    if (!value.colors.empty()) {
        SystemColors colors;
        for (std::size_t role = 0; role < SystemColors::kRoleCount; ++role) {
            colors.set(static_cast<SystemColors::Role>(role), core::ContractValues::fromC(value.colors[role]));
        }

        result.forcedColors = colors;
    }

    // A platform that tells no time keeps the default of it, as one that tells a time that no person works with does.
    const std::array<std::tuple<const SystemValue::Range*, float, float*>, 3> times{{{&SystemValue::kDoubleClickInterval, value.doubleClickInterval, &result.doubleClickInterval}, {&SystemValue::kDoubleTapInterval, value.doubleTapInterval, &result.doubleTapInterval}, {&SystemValue::kLongPressDuration, value.longPressDuration, &result.longPressDuration}}};
    for (const auto& [range, told, time] : times) {
        if (const float checked = told != 0.0F ? SystemValue::check(*range, told) : 0.0F; checked > 0.0F) {
            *time = checked;
        }
    }

    return result;
}

} // namespace haylen::platform
