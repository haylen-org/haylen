#include "content/UpdateTexts.hpp"

#include <cstddef>
#include <format>
#include <optional>

#include "haylen/content/ContentManager.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/Engine.hpp"
#include "localization/EngineText.hpp"

namespace haylen::content {

UpdateTexts::UpdateTexts(const core::Engine& engine) : catalogs(engine.findClient<localization::CatalogsClient>()), formatter(engine.findClient<localization::FormatterClient>()) {}

std::string_view UpdateTexts::getEnglish(Id id) noexcept {
    switch (id) {
    case Id::TryAgain:
        return "Try again";
    case Id::Quit:
        return "Quit";
    case Id::Checking:
        return "Checking the content on the device.";
    case Id::Downloading:
        return "Downloading the content of the app, {received} of {total}.";
    case Id::DownloadFailed:
        return "The content of the app could not be downloaded. Try again later.";
    case Id::Offline:
        return "The device is offline or the server cannot be reached. Connect to the internet and try again.";
    case Id::RoomNeeded:
        return "The device needs {size} of free room for the content. Free some room and try again.";
    case Id::DeviceFull:
        return "The device ran out of room while the content downloaded. Free some room and try again.";
    case Id::BrowserFull:
        return "The browser keeps no more content for this site. Free some of its storage and try again.";
    case Id::Missing:
        return "The content that the app needs is not on the device. Install the app again.";
    case Id::Bytes:
        return "{count} bytes";
    case Id::Kilobytes:
        return "{size} KB";
    case Id::Megabytes:
        return "{size} MB";
    case Id::Gigabytes:
        return "{size} GB";
    case Id::Terabytes:
        return "{size} TB";
    }

    return {};
}

std::string UpdateTexts::get(Id id, const core::Variant& arguments) const {
    const std::string key = std::string(kPrefix).append(core::EnumNames<Id>::name(id));
    std::string text;
    localization::EngineText::write(text, catalogs, key, getEnglish(id), arguments);
    return text;
}

std::string UpdateTexts::getSize(std::uint64_t bytes) const {
    constexpr std::array<Id, 4> kUnits = {Id::Kilobytes, Id::Megabytes, Id::Gigabytes, Id::Terabytes};

    if (bytes < 1000) {
        return get(Id::Bytes, core::Variant::fromMap({{"count", core::Variant::of(static_cast<std::int64_t>(bytes))}}));
    }

    auto value = static_cast<double>(bytes) / 1000.0;
    std::size_t unit = 0;
    while (value >= 1000.0 && unit + 1 < kUnits.size()) {
        value /= 1000.0;
        ++unit;
    }

    // The number takes the decimal mark of the language, and an app without languages reads as English does.
    const std::string_view language = catalogs.isPresent() ? catalogs.getLanguage() : std::string_view();
    const std::string size = language.empty() || !formatter.isPresent() ? std::format("{:.1f}", value) : std::string(formatter.formatNumber(language, value, {.hasMinimumFractionDigits = true, .minimumFractionDigits = 1, .hasMaximumFractionDigits = true, .maximumFractionDigits = 1}));
    return get(kUnits[unit], core::Variant::fromMap({{"size", core::Variant::of(size)}}));
}

// The reasons that a person can act on have a sentence of their own, and the log of the app names every other one.
std::string UpdateTexts::getFailure(const Error& error) const {
    switch (error.getCode()) {
    case Error::Code::Offline:
    case Error::Code::Timeout:
    case Error::Code::UpdateInterrupted:
        return get(Id::Offline);
    case Error::Code::DiskFull:
        if (const std::optional<std::uint64_t> required = error.getDetails().requiredBytes) {
            return get(Id::RoomNeeded, core::Variant::fromMap({{"size", core::Variant::of(getSize(*required))}}));
        }

        return get(error.getDetails().overQuota ? Id::BrowserFull : Id::DeviceFull);
    case Error::Code::StoreAssetUnavailable:
        return get(Id::Missing);
    default:
        return get(Id::DownloadFailed);
    }
}

std::string UpdateTexts::getStatus(const ContentManager& content) const {
    if (content.getStatus() == ContentManager::Status::Failed) {
        const std::optional<Error>& error = content.getError();
        return error ? getFailure(*error) : get(Id::DownloadFailed);
    }

    const ContentManager::Progress& progress = content.getProgress();
    if (progress.totalBytes == 0) {
        return get(Id::Checking);
    }

    return get(Id::Downloading, core::Variant::fromMap({{"received", core::Variant::of(getSize(progress.receivedBytes))}, {"total", core::Variant::of(getSize(progress.totalBytes))}}));
}

} // namespace haylen::content
