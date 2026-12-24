#pragma once

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>

#include "core/WideText.hpp"
#include "haylen/localization/FormatterProvider.hpp"
#include "runtime/cldr/Formatter.hpp"

namespace haylen::platform::windows {

// The formatter of Windows, which writes numbers, dates and lists through the ICU that Windows 10 1903 and later hold in `icu.dll`, a component of the system whose C functions Microsoft documents. The lists joined with "or" need the ICU of a later Windows, so on an earlier one the formatter of the CLDR writes them. It also writes the compact numbers of the languages that it has, whose rounding ICU lets nobody choose.
class Formatter final : public localization::FormatterProvider {
  public:
    using Client = localization::FormatterClient;

    Formatter();

    [[nodiscard]] std::string_view formatNumber(std::string_view language, double value, const Client::NumberOptions& options) override;
    [[nodiscard]] std::string_view formatDate(std::string_view language, std::int64_t seconds, const Client::DateOptions& options) override;
    [[nodiscard]] std::string_view formatList(std::string_view language, std::span<const HaylenString> items, Client::ListType type) override;
    [[nodiscard]] Client::Calendar getCalendar(std::string_view language) override;
    [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t month, Client::Width width) override;
    [[nodiscard]] std::string_view getDayName(std::string_view language, Client::Weekday day, Client::Width width) override;
    [[nodiscard]] std::string_view getDayPeriodName(std::string_view language, Client::DayPeriod period) override;

  private:
    using Status = int;
    using Close = void(__cdecl*)(void* object);
    using Object = std::unique_ptr<void, Close>;
    using OpenNumbers = void*(__cdecl*)(int style, const wchar_t* pattern, std::int32_t patternLength, const char* locale, void* parseError, Status* status);
    using SetNumberAttribute = void(__cdecl*)(void* format, int attribute, std::int32_t value);
    using SetNumberText = void(__cdecl*)(void* format, int attribute, const wchar_t* value, std::int32_t length, Status* status);
    using FormatDouble = std::int32_t(__cdecl*)(const void* format, double value, wchar_t* result, std::int32_t capacity, void* position, Status* status);
    using OpenDates = void*(__cdecl*)(int timeStyle, int dateStyle, const char* locale, const wchar_t* zone, std::int32_t zoneLength, const wchar_t* pattern, std::int32_t patternLength, Status* status);
    using FormatMoment = std::int32_t(__cdecl*)(const void* format, double moment, wchar_t* result, std::int32_t capacity, void* position, Status* status);
    using GetSymbol = std::int32_t(__cdecl*)(const void* format, int type, std::int32_t index, wchar_t* result, std::int32_t capacity, Status* status);
    using OpenList = void*(__cdecl*)(const char* locale, Status* status);
    using OpenListOfType = void*(__cdecl*)(const char* locale, int type, int width, Status* status);
    using FormatItems = std::int32_t(__cdecl*)(const void* format, const wchar_t* const items[], const std::int32_t* lengths, std::int32_t count, wchar_t* result, std::int32_t capacity, Status* status);
    using OpenCalendar = void*(__cdecl*)(const wchar_t* zone, std::int32_t length, const char* locale, int type, Status* status);
    using GetCalendarAttribute = std::int32_t(__cdecl*)(const void* calendar, int attribute);
    using OpenPatterns = void*(__cdecl*)(const char* locale, Status* status);
    using BestPattern = std::int32_t(__cdecl*)(void* generator, const wchar_t* skeleton, std::int32_t length, wchar_t* result, std::int32_t capacity, Status* status);
    using ForLanguageTag = std::int32_t(__cdecl*)(const char* tag, char* locale, std::int32_t capacity, std::int32_t* parsed, Status* status);

    // The values of the enums of the C API of ICU that the formatter passes, which the documentation of ICU fixes.
    static constexpr int kNumberDecimal = 1;
    static constexpr int kNumberCurrency = 2;
    static constexpr int kNumberPercent = 3;
    static constexpr int kNumberCompact = 14;
    static constexpr int kGroupingUsed = 1;
    static constexpr int kMaximumFractionDigits = 6;
    static constexpr int kRoundingMode = 11;
    static constexpr int kMinimumGroupingDigits = 22;
    static constexpr int kRoundHalfUp = 6;
    static constexpr int kMinimumFractionDigits = 7;
    static constexpr int kCurrencyCode = 5;
    static constexpr int kDateNone = -1;
    static constexpr int kTimeShort = 3;
    static constexpr int kAmPm = 5;
    static constexpr int kStandaloneMonths = 10;
    static constexpr int kStandaloneShortMonths = 11;
    static constexpr int kStandaloneWeekdays = 13;
    static constexpr int kStandaloneShortWeekdays = 14;
    static constexpr int kGregorian = 1;
    static constexpr int kFirstDayOfWeek = 1;
    static constexpr int kListWide = 0;
    static constexpr Status kBufferOverflow = 15;
    static constexpr std::int32_t kLocaleCapacity = 157;
    static constexpr std::int32_t kTextCapacity = 64;

    template <typename Function> [[nodiscard]] Function find(const char* name) const {
        const FARPROC found = GetProcAddress(icu.get(), name);
        return reinterpret_cast<Function>(reinterpret_cast<void (*)()>(found));
    }

    // Runs a function of ICU that writes text into a buffer, once more with the length it asks for when the buffer is too short, and keeps the text as UTF-8 for the answer.
    template <typename Write> std::string_view write(std::string_view language, Write&& writeText) {
        Status status = 0;
        wide.resize(kTextCapacity);
        std::int32_t length = writeText(wide.data(), static_cast<std::int32_t>(wide.size()), &status);
        if (status == kBufferOverflow) {
            status = 0;
            wide.resize(static_cast<std::size_t>(length));
            length = writeText(wide.data(), static_cast<std::int32_t>(wide.size()), &status);
        }

        check(status, language);
        wide.resize(static_cast<std::size_t>(length));
        result = core::WideText::toUtf8(wide);
        return result;
    }

    [[nodiscard]] std::string toLocale(std::string_view language) const;
    [[nodiscard]] Object openDates(std::string_view language, int timeStyle, int dateStyle, std::wstring_view zone) const;
    static void check(Status status, std::string_view language);
    [[nodiscard]] static int toDateStyle(Client::DateStyle style) noexcept;
    [[nodiscard]] static std::wstring toZone(const Client::DateOptions& options);

    std::unique_ptr<std::remove_pointer_t<HMODULE>, decltype(&FreeLibrary)> icu{nullptr, &FreeLibrary};
    OpenNumbers openNumbers = nullptr;
    SetNumberAttribute setNumberAttribute = nullptr;
    SetNumberText setNumberText = nullptr;
    FormatDouble formatDouble = nullptr;
    Close closeNumbers = nullptr;
    OpenDates openDateFormat = nullptr;
    FormatMoment formatMoment = nullptr;
    GetSymbol getSymbol = nullptr;
    Close closeDates = nullptr;
    OpenList openList = nullptr;
    OpenListOfType openListOfType = nullptr;
    FormatItems formatItems = nullptr;
    Close closeList = nullptr;
    OpenCalendar openCalendar = nullptr;
    GetCalendarAttribute getCalendarAttribute = nullptr;
    Close closeCalendar = nullptr;
    OpenPatterns openPatterns = nullptr;
    BestPattern bestPattern = nullptr;
    Close closePatterns = nullptr;
    ForLanguageTag forLanguageTag = nullptr;
    cldr::Formatter cldr;
    std::wstring wide;
    std::string result;
};

} // namespace haylen::platform::windows
