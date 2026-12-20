#include "platform/linux/LinuxTimeZoneReader.hpp"

#include <algorithm>
#include <cctype>

namespace haylen::platform {

// A `TZ` that describes its rules instead of naming a zone, such as `CET-1CEST,M3.5.0,M10.5.0/3`, has no IANA name.
std::string LinuxTimeZoneReader::read(std::string_view tz, std::string_view localTime) {
    if (tz.empty()) {
        return getZoneName(localTime);
    }

    if (tz.starts_with(':')) {
        tz.remove_prefix(1);
    }

    if (tz.find("zoneinfo/") != std::string_view::npos) {
        return getZoneName(tz);
    }

    return isZoneName(tz) ? std::string(tz) : std::string();
}

std::string LinuxTimeZoneReader::getZoneName(std::string_view path) {
    const std::size_t found = path.find("zoneinfo/");
    return found == std::string_view::npos ? std::string() : std::string(path.substr(found + 9));
}

bool LinuxTimeZoneReader::isZoneName(std::string_view name) {
    return !name.empty() && !name.starts_with('/') && std::ranges::all_of(name, [](char character) { return std::isalnum(static_cast<unsigned char>(character)) != 0 || character == '/' || character == '_' || character == '-' || character == '+'; });
}

} // namespace haylen::platform
