#pragma once

#include <array>
#include <map>
#include <string>
#include <vector>

namespace haylen::platform::cldr {

// The forms of one locale of the CLDR that the formatter of the CLDR writes, with every form that the locale inherits from its parents filled in.
struct Locale {
    // The patterns of a compact number from one power of ten, by the name of the plural category of the shown number.
    struct Compact {
        int power = 0;
        std::map<std::string, std::string, std::less<>> forms;
    };

    // A period of the day that the field `B` names, from its first minute to the minute before the next period.
    struct Period {
        int from = 0;
        int before = 0;
        std::string name;
    };

    std::array<std::string, 10> digits;
    std::string decimalMark;
    std::string groupMark;
    std::string percentSign;
    std::string minusSign;
    int minimumGroupingDigits = 1;
    std::string decimal;
    std::string percent;
    std::string currency;
    std::vector<Compact> compact;
    std::map<std::string, std::string, std::less<>> currencies;
    std::array<std::string, 4> dates;
    std::string time;
    std::array<std::string, 4> dateTimes;
    std::array<std::string, 12> months;
    std::array<std::string, 12> shortMonths;
    std::array<std::string, 12> standaloneMonths;
    std::array<std::string, 12> standaloneShortMonths;
    std::array<std::string, 7> days;
    std::array<std::string, 7> shortDays;
    std::array<std::string, 7> standaloneDays;
    std::array<std::string, 7> standaloneShortDays;
    std::string am;
    std::string pm;
    std::array<std::string, 2> eras;
    std::vector<Period> periods;
    int firstDay = 0;
    std::array<std::string, 4> andList;
    std::array<std::string, 4> orList;
};

} // namespace haylen::platform::cldr
