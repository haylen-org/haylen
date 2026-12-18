#include "haylen/platform/System.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <ctime>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "localization/LocalTime.hpp"
#include "platform/ContractAnswers.hpp"
#include "platform/ContractClipboard.hpp"
#include "platform/Host.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/SystemService.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

const std::array<std::pair<std::string_view, Theme>, 2> System::kThemeNames{{{"light", Theme::Light}, {"dark", Theme::Dark}}};
const std::array<std::pair<std::string_view, ThermalState>, 5> System::kThermalStateNames{{{"unknown", ThermalState::Unknown}, {"nominal", ThermalState::Nominal}, {"fair", ThermalState::Fair}, {"serious", ThermalState::Serious}, {"critical", ThermalState::Critical}}};

// The app starts with what the platform reported last, so only what changes while it runs reaches it as an event.
System::System(Host& owner, core::EventBus& bus, std::string gpuName) : events(bus), reports(RuntimeServices::require<SystemStateClient>(owner.getKernel())), clipboard(RuntimeServices::find<ClipboardClient>(owner.getKernel())), gamepads(RuntimeServices::find<GamepadsClient>(owner.getKernel())), info(SystemService::fromContract(RuntimeServices::require<SystemClient>(owner.getKernel()).getInfo())), revision(reports.getRevision()), theme(SystemStateService::fromContract(reports.getTheme())), battery(SystemStateService::fromContract(reports.getBattery())), powerSaving(SystemStateService::fromContract(reports.getPowerSaving())), thermalState(SystemStateService::fromContract(reports.getThermalState())), timeZone(reports.getTimeZone()), languages(readLanguages(reports)) {
    info.gpuName = std::move(gpuName);
}

const SystemInfo& System::getInfo() const noexcept {
    return info;
}

Theme System::getTheme() const noexcept {
    return theme;
}

const Battery& System::getBattery() const noexcept {
    return battery;
}

std::optional<bool> System::getPowerSaving() const noexcept {
    return powerSaving;
}

ThermalState System::getThermalState() const noexcept {
    return thermalState;
}

const std::string& System::getTimeZone() const noexcept {
    return timeZone;
}

const std::vector<std::string>& System::getLanguages() const noexcept {
    return languages;
}

std::string System::getClipboard() const {
    return std::string(clipboard.getText());
}

void System::readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback) {
    Callback reply = awaitReply(std::move(callback));
    if (!clipboard.isPresent()) {
        reply({.state = SystemAnswer::State::Unsupported, .message = std::string(ClipboardClient::kAbsent)}, {});
        return;
    }

    clipboard.readText(ContractClipboard::make(std::move(reply)));
}

void System::setClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback) {
    std::function<void(SystemAnswer)> reply = awaitAnswer(std::move(callback));
    if (!clipboard.isPresent()) {
        reply({.state = SystemAnswer::State::Unsupported, .message = std::string(ClipboardClient::kAbsent)});
        return;
    }

    clipboard.setText(text, ContractAnswers::make(std::move(reply)));
}

// The platform may answer during the call, and the answer waits for the next pump like any other. A call without a callback, such as a copy of the UI, keeps none.
System::Callback System::awaitReply(Callback callback) {
    const std::uint64_t id = nextRequest++;
    if (callback) {
        pending.emplace(id, std::move(callback));
    }

    // clang-format off
    return [shared = std::weak_ptr<Inbox>(inbox), id](SystemAnswer answer, std::string text) {
        if (const std::shared_ptr<Inbox> alive = shared.lock()) {
            const std::scoped_lock lock(alive->mutex);
            alive->replies.push_back({.id = id, .answer = std::move(answer), .text = std::move(text)});
        }
    };
    // clang-format on
}

std::function<void(SystemAnswer)> System::awaitAnswer(std::function<void(SystemAnswer)> callback) {
    // clang-format off
    Callback reply = awaitReply(callback ? Callback([callback = std::move(callback)](SystemAnswer answer, std::string) { callback(std::move(answer)); }) : Callback());
    // clang-format on
    return [reply = std::move(reply)](SystemAnswer answer) { reply(std::move(answer), {}); };
}

void System::rumbleGamepad(std::size_t index, float low, float high, float seconds) {
    if (index >= input::Input::kMaxGamepads) {
        throw std::invalid_argument("A rumble needs a gamepad from 1 to " + std::to_string(input::Input::kMaxGamepads) + ".");
    }

    if (!(low >= 0.0F && low <= 1.0F) || !(high >= 0.0F && high <= 1.0F)) {
        throw std::invalid_argument("The motors of a rumble run from 0 to 1.");
    }

    if (!std::isfinite(seconds) || seconds <= 0.0F) {
        throw std::invalid_argument("A rumble lasts a positive number of seconds.");
    }

    rumbling.set(index);
    gamepads.rumble(static_cast<std::uint32_t>(index), low, high, seconds);
}

void System::stopRumbles() {
    for (std::size_t index = 0; index < rumbling.size(); ++index) {
        if (rumbling.test(index)) {
            gamepads.rumble(static_cast<std::uint32_t>(index), 0.0F, 0.0F, 0.0F);
        }
    }

    rumbling.reset();
}

bool System::pump() {
    std::vector<Reply> replies;
    {
        const std::scoped_lock lock(inbox->mutex);
        replies.swap(inbox->replies);
    }

    for (Reply& reply : replies) {
        const auto found = pending.find(reply.id);
        if (found == pending.end()) {
            continue;
        }

        const Callback callback = std::move(found->second);
        pending.erase(found);
        callback(std::move(reply.answer), std::move(reply.text));
    }

    return publishChanges() || !replies.empty();
}

// The revision tells of a report without reading every value, and a value that changed back between two frames publishes nothing.
bool System::publishChanges() {
    const std::uint64_t reported = reports.getRevision();
    if (reported == revision) {
        return false;
    }

    revision = reported;
    bool published = false;
    const Theme reportedTheme = SystemStateService::fromContract(reports.getTheme());
    if (reportedTheme != theme) {
        published = true;
        theme = reportedTheme;
        events.emit(SystemThemeChanged{.theme = theme});
    }

    const Battery reportedBattery = SystemStateService::fromContract(reports.getBattery());
    if (reportedBattery != battery) {
        published = true;
        battery = reportedBattery;
        events.emit(BatteryChanged{.battery = battery});
    }

    const std::optional<bool> reportedPowerSaving = SystemStateService::fromContract(reports.getPowerSaving());
    if (reportedPowerSaving != powerSaving) {
        published = true;
        powerSaving = reportedPowerSaving;
        events.emit(PowerSavingChanged{.enabled = powerSaving});
    }

    const ThermalState reportedThermalState = SystemStateService::fromContract(reports.getThermalState());
    if (reportedThermalState != thermalState) {
        published = true;
        thermalState = reportedThermalState;
        events.emit(ThermalStateChanged{.state = thermalState});
    }

    const std::string_view reportedTimeZone = reports.getTimeZone();
    if (reportedTimeZone != timeZone) {
        published = true;
        // The C library keeps the zone it read first, so the local times of the app follow a new one only once it reads the zone again.
        timeZone = reportedTimeZone;
        localization::LocalTime::reloadZone();
        events.emit(TimeZoneChanged{.timeZone = timeZone});
    }

    std::vector<std::string> reportedLanguages = readLanguages(reports);
    if (reportedLanguages != languages) {
        languages = std::move(reportedLanguages);
        events.emit(SystemLanguagesChanged{.languages = languages});
        published = true;
    }

    return published;
}

std::vector<std::string> System::readLanguages(const SystemStateClient& reports) {
    const SystemStateClient::Languages reported = reports.getLanguages();
    std::vector<std::string> tags;
    tags.reserve(reported.tags.size());
    for (const HaylenString tag : reported.tags) {
        tags.emplace_back(core::ContractValues::fromC(tag));
    }

    return tags;
}

std::string_view System::themeName(Theme value) noexcept {
    return std::ranges::find(kThemeNames, value, &std::pair<std::string_view, Theme>::second)->first;
}

std::optional<Theme> System::themeFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kThemeNames, name, &std::pair<std::string_view, Theme>::first);
    return found != kThemeNames.end() ? std::optional(found->second) : std::nullopt;
}

std::string_view System::thermalStateName(ThermalState value) noexcept {
    return std::ranges::find(kThermalStateNames, value, &std::pair<std::string_view, ThermalState>::second)->first;
}

std::optional<ThermalState> System::thermalStateFromName(std::string_view name) noexcept {
    const auto found = std::ranges::find(kThermalStateNames, name, &std::pair<std::string_view, ThermalState>::first);
    return found != kThermalStateNames.end() ? std::optional(found->second) : std::nullopt;
}

void System::registerEvents(core::TypeRegistry& types) {
    types.add<SystemThemeChanged>();
    types.add<BatteryChanged>();
    types.add<PowerSavingChanged>();
    types.add<ThermalStateChanged>();
    types.add<TimeZoneChanged>();
    types.add<SystemLanguagesChanged>();
}

} // namespace haylen::platform
