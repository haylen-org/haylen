#include "haylen/platform/System.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <ctime>
#include <format>
#include <optional>
#include <string>
#include <utility>

#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/platform/ContractAnswers.hpp"
#include "haylen/platform/SystemClient.hpp"
#include "localization/LocalTime.hpp"
#include "platform/ContractClipboard.hpp"
#include "platform/LicenseReader.hpp"
#include "platform/RuntimeServices.hpp"
#include "platform/SystemService.hpp"
#include "platform/SystemStateService.hpp"
#include "platform/SystemValue.hpp"

namespace haylen::platform {

// The app starts with what the platform reported last, so only what changes while it runs reaches it as an event.
System::System(core::Kernel& kernel, core::JobSystem& jobs, core::EventBus& bus, std::string gpuName) : events(bus), reports(RuntimeServices::require<SystemStateClient>(kernel)), clipboard(RuntimeServices::find<ClipboardClient>(kernel)), licenses(std::make_unique<LicenseReader>(jobs, RuntimeServices::find<NoticesClient>(kernel))), info(SystemService::fromContract(RuntimeServices::require<SystemClient>(kernel).getInfo())), revision(reports.getRevision()), theme(SystemStateService::fromContract(reports.getTheme())), battery(SystemStateService::fromContract(reports.getBattery())), powerSaving(SystemStateService::fromContract(reports.getPowerSaving())), thermalState(SystemStateService::fromContract(reports.getThermalState())), timeZone(reports.getTimeZone()), languages(readLanguages(reports)) {
    info.gpuName = std::move(gpuName);

    // A 0 says that the system tells nothing.
    const std::array<std::pair<const SystemValue::Range*, float*>, 5> numbers{{{&SystemValue::kScrollFriction, &info.scrollFriction}, {&SystemValue::kTouchSlop, &info.touchSlop}, {&SystemValue::kMinimumFlingSpeed, &info.minimumFlingSpeed}, {&SystemValue::kMaximumFlingSpeed, &info.maximumFlingSpeed}, {&SystemValue::kTouchTarget, &info.touchTarget}}};
    for (const auto& [range, number] : numbers) {
        *number = *number != 0.0F ? SystemValue::check(*range, *number) : 0.0F;
    }
}

System::~System() = default;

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

void System::readClipboard(std::function<void(SystemAnswer answer, std::string text)> callback, core::Lifetime owner) {
    Callback reply = awaitReply(owner.guard(std::move(callback)));
    if (!clipboard.isPresent()) {
        reply({.state = SystemAnswer::State::Unsupported, .message = std::string(ClipboardClient::kAbsent)}, {});
        return;
    }

    clipboard.readText(ContractClipboard::make(std::move(reply)));
}

void System::writeClipboard(std::string_view text, std::function<void(SystemAnswer answer)> callback, core::Lifetime owner) {
    std::function<void(SystemAnswer)> reply = awaitAnswer(std::move(callback), std::move(owner));
    if (!clipboard.isPresent()) {
        reply({.state = SystemAnswer::State::Unsupported, .message = std::string(ClipboardClient::kAbsent)});
        return;
    }

    clipboard.setText(text, ContractAnswers::make(std::move(reply)));
}

void System::readLicenses(std::function<void(core::Result<std::vector<License>> licenses)> callback, core::Lifetime owner) {
    licenses->read(owner.guard(std::move(callback)));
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

std::function<void(SystemAnswer)> System::awaitAnswer(std::function<void(SystemAnswer)> callback, core::Lifetime owner) {
    callback = owner.guard(std::move(callback));
    // clang-format off
    Callback reply = awaitReply(callback ? Callback([callback = std::move(callback)](SystemAnswer answer, std::string) { callback(std::move(answer)); }) : Callback());
    // clang-format on
    return [reply = std::move(reply)](SystemAnswer answer) { reply(std::move(answer), {}); };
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

    const bool read = licenses->pump();
    return publishChanges() || read || !replies.empty();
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

void System::addEvents(core::TypeRegistry& types) {
    types.add<SystemThemeChanged>();
    types.add<BatteryChanged>();
    types.add<PowerSavingChanged>();
    types.add<ThermalStateChanged>();
    types.add<TimeZoneChanged>();
    types.add<SystemLanguagesChanged>();
}

} // namespace haylen::platform
