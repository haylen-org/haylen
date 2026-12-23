#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/FormatterClient.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::content {

class ContentManager;
class Error;

// The texts that the person reads while the app waits for the content it needs to start. Each one has a key of the localization catalog, `haylen.content.` with its name, such as `haylen.content.tryAgain`, and an English text that shows while the catalog lacks the key, such as while the languages of the app still download.
class UpdateTexts final {
  public:
    enum class Id : std::uint8_t {
        TryAgain,
        Quit,
        Checking,
        Downloading,
        DownloadFailed,
        Offline,
        RoomNeeded,
        DeviceFull,
        BrowserFull,
        Missing,
        Bytes,
        Kilobytes,
        Megabytes,
        Gigabytes,
        Terabytes,
    };

    static constexpr std::string_view kPrefix = "haylen.content.";

    explicit UpdateTexts(const core::Engine& engine);

    // Returns a text in the current language of the app, whose placeholders take the arguments.
    [[nodiscard]] std::string get(Id id, const core::Variant& arguments = {}) const;

    // Returns the sentence under the progress bar, which every update screen receives: what downloads, or why the content could not come.
    [[nodiscard]] std::string getStatus(const ContentManager& content) const;

    // Returns the bytes in the units people read, such as `12.4 MB`.
    [[nodiscard]] std::string getSize(std::uint64_t bytes) const;

  private:
    [[nodiscard]] static std::string_view getEnglish(Id id) noexcept;
    [[nodiscard]] std::string getFailure(const Error& error) const;

    localization::CatalogsClient catalogs;
    localization::FormatterClient formatter;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::UpdateTexts::Id> : EnumTable<haylen::content::UpdateTexts::Id> {
    static constexpr std::array<Entry, 15> kNames{{
        {"tryAgain", Value::TryAgain},
        {"quit", Value::Quit},
        {"checking", Value::Checking},
        {"downloading", Value::Downloading},
        {"downloadFailed", Value::DownloadFailed},
        {"offline", Value::Offline},
        {"roomNeeded", Value::RoomNeeded},
        {"deviceFull", Value::DeviceFull},
        {"browserFull", Value::BrowserFull},
        {"missing", Value::Missing},
        {"bytes", Value::Bytes},
        {"kilobytes", Value::Kilobytes},
        {"megabytes", Value::Megabytes},
        {"gigabytes", Value::Gigabytes},
        {"terabytes", Value::Terabytes},
    }};
};

} // namespace haylen::core
