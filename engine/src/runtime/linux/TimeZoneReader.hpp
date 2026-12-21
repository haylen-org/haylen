#pragma once

#include <string>
#include <string_view>

namespace haylen::platform::linux {

// Reads the time zone from the variable `TZ` and the link `/etc/localtime`. It compiles on every platform, so the tests of every host check it.
class TimeZoneReader final {
  public:
    // The IANA name that `TZ` gives, with or without a leading colon or as a file of the time zone database, and without `TZ` the name at the end of the target of the link `/etc/localtime`.
    [[nodiscard]] static std::string read(std::string_view tz, std::string_view localTime);

  private:
    [[nodiscard]] static std::string getZoneName(std::string_view path);
    [[nodiscard]] static bool isZoneName(std::string_view name);
};

} // namespace haylen::platform::linux
