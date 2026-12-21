#include "platform/web/WebSystemReports.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/platform/Battery.hpp"
#include "haylen/platform/Event.hpp"
#include "haylen/platform/SystemColors.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/platform/Theme.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"

namespace haylen::platform {

void WebSystemReports::reportNetwork(bool online) {
    Player::handleEvent({.type = Event::Type::NetworkChanged, .online = online});
}

void WebSystemReports::reportTheme(bool dark) {
    Process::getCurrent().getSystemState().reportTheme(dark ? Theme::Dark : Theme::Light);
}

void WebSystemReports::reportTimeZone(const char* zone) {
    Process::getCurrent().getSystemState().reportTimeZone(zone);
}

void WebSystemReports::reportLanguages(const char* json) {
    const std::string_view text(json);
    std::vector<std::string> languages;
    try {
        languages = core::Json::parse(text).get<std::vector<std::string>>();
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, text, "The list of languages that the page reported"));
    }

    Process::getCurrent().getSystemState().reportLanguages(languages);
}

void WebSystemReports::reportBattery(double level, bool charging, bool full) {
    Battery battery{.level = static_cast<float>(level)};
    if (full) {
        battery.state = Battery::State::Full;
    } else if (charging) {
        battery.charging = true;
        battery.state = Battery::State::Charging;
    } else {
        battery.state = Battery::State::Discharging;
    }

    Process::getCurrent().getSystemState().reportBattery(battery);
}

// The default font size of the browser grows text of every size alike, and the browser tells nothing about screen readers, so the page never reports one.
void WebSystemReports::reportAccessibility(double textScale, bool reducedMotion, bool highContrast, bool reducedTransparency, const char* forcedColors) {
    const TextCurve textCurve = TextCurve::uniform(static_cast<float>(textScale));
    std::optional<SystemColors> colors;
    if (*forcedColors != '\0') {
        const core::Json values = core::Json::parse(forcedColors);
        colors.emplace();
        for (std::size_t index = 0; index < SystemColors::kRoleCount; ++index) {
            colors->set(static_cast<SystemColors::Role>(index), math::Color::fromHex(values.at(index).get<std::uint32_t>()));
        }
    }

    Process::getCurrent().getSystemState().reportAccessibilitySettings({.textScale = textCurve.getFactor(), .textCurve = textCurve, .reducedMotion = reducedMotion, .highContrast = highContrast, .reducedTransparency = reducedTransparency, .screenReader = false, .forcedColors = colors});
}

} // namespace haylen::platform
