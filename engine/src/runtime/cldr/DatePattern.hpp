#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/localization/Calendar.hpp"
#include "runtime/cldr/Locale.hpp"

namespace haylen::platform::cldr {

// Writes a moment by a date or time pattern of the CLDR, such as `EEEE, MMMM d, y` or `h:mm a`, with the names and the digits of the locale. Text in quotes stays as it is, and two quotes write one.
class DatePattern final {
  public:
    static void write(const Locale& locale, std::string_view pattern, const localization::Calendar::Fields& fields, std::string& text);

  private:
    static void writeField(const Locale& locale, char letter, std::size_t count, const localization::Calendar::Fields& fields, std::string& text);
    static void writeNumber(const Locale& locale, std::int64_t value, std::size_t width, std::string& text);
    [[nodiscard]] static std::string_view findPeriod(const Locale& locale, const localization::Calendar::Fields& fields);
};

} // namespace haylen::platform::cldr
