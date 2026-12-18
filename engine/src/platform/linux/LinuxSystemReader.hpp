#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/platform/Battery.hpp"

namespace haylen::platform {

// Reads what Linux tells about the device from the texts of its files and variables: the distribution in `/etc/os-release`, the processor in `/proc/cpuinfo`, the languages in `LANGUAGE`, `LC_ALL`, `LC_MESSAGES` and `LANG` and the time zone in `TZ` and the link `/etc/localtime`, and the battery from the properties of the display device of UPower. It compiles on every platform, so the tests of every host check it with files of their own.
class LinuxSystemReader final {
  public:
    // The properties of a power device of UPower: `IsPresent`, `Type`, `State` and `Percentage`.
    struct Device {
        bool present = false;
        std::uint32_t type = 0;
        std::uint32_t state = 0;
        double percentage = 0.0;
    };

    // The whole text of a file, which is empty when the file cannot be read.
    [[nodiscard]] static std::string readText(const std::filesystem::path& file);

    // The first line of a file without the spaces around it, as the attributes of `/sys` hold their values.
    [[nodiscard]] static std::string readValue(const std::filesystem::path& file);

    // The distribution that `PRETTY_NAME` names, or `VERSION_ID` without it, followed by the release of the kernel, such as `Ubuntu 24.04.1 LTS (Linux 6.8.0-45-generic)`.
    [[nodiscard]] static std::string readOsVersion(std::string_view osRelease, std::string_view kernel);

    // The `model name` of the first processor, which ARM processors often leave out.
    [[nodiscard]] static std::string readCpuName(std::string_view cpuInfo);

    // The battery that the display device of UPower describes, which sums up the batteries of the system and leaves out those of devices such as mice, and `None` when the device is no battery or no battery is present.
    [[nodiscard]] static Battery readBattery(const Device& device);

    // The locale of a variable such as `LANG` as a BCP 47 tag, such as `pt-BR` for `pt_BR.UTF-8`. The C and POSIX locales name no language, so their tag is empty.
    [[nodiscard]] static std::string toLanguageTag(std::string_view locale);

    // The languages the way gettext reads them: the list of `LANGUAGE` in the order of preference, separated by colons, followed by the locale of messages, which is the first of `LC_ALL`, `LC_MESSAGES` and `LANG` that is set, each once. A locale of messages that names no language, such as `C`, leaves `LANGUAGE` unread.
    [[nodiscard]] static std::vector<std::string> readLanguages(std::string_view language, std::string_view all, std::string_view messages, std::string_view lang);

    // The IANA name that `TZ` gives, with or without a leading colon or as a file of the time zone database, and without `TZ` the name at the end of the target of the link `/etc/localtime`.
    [[nodiscard]] static std::string readTimeZone(std::string_view tz, std::string_view localTime);

  private:
    static constexpr std::uint32_t kBatteryType = 2;
    static constexpr std::uint32_t kCharging = 1;
    static constexpr std::uint32_t kDischarging = 2;
    static constexpr std::uint32_t kEmpty = 3;
    static constexpr std::uint32_t kFullyCharged = 4;
    static constexpr std::uint32_t kPendingCharge = 5;
    static constexpr std::uint32_t kPendingDischarge = 6;

    [[nodiscard]] static std::vector<std::string_view> splitLines(std::string_view text);
    [[nodiscard]] static std::string_view trim(std::string_view text);
    [[nodiscard]] static std::string unquote(std::string_view value);
    static void addLanguage(std::vector<std::string>& tags, std::string_view locale);
    [[nodiscard]] static std::string getZoneName(std::string_view path);
    [[nodiscard]] static bool isZoneName(std::string_view name);
};

} // namespace haylen::platform
