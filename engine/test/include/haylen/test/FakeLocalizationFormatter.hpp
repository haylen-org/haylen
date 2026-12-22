// The command "haylen engine contract" generates this file from `engine/contract/localization.json`, and the digest of the rest of the file is `069c863856529be466dd0e695acb3b46eeb5eccd0ae586f4863b1809db27027c`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/localization/FormatterProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.localization.Formatter`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeLocalizationFormatter final : public haylen::localization::FormatterProvider {
  public:
    struct Answers {
        std::function<std::string_view(std::string_view language, double value, const haylen::localization::FormatterClient::NumberOptions& options)> formatNumber;
        std::function<std::string_view(std::string_view language, std::int64_t seconds, const haylen::localization::FormatterClient::DateOptions& options)> formatDate;
        std::function<std::string_view(std::string_view language, std::span<const HaylenString> items, haylen::localization::FormatterClient::ListType type)> formatList;
        std::function<haylen::localization::FormatterClient::Calendar(std::string_view language)> getCalendar;
        std::function<std::string_view(std::string_view language, std::int32_t month, haylen::localization::FormatterClient::Width width)> getMonthName;
        std::function<std::string_view(std::string_view language, haylen::localization::FormatterClient::Weekday day, haylen::localization::FormatterClient::Width width)> getDayName;
        std::function<std::string_view(std::string_view language, haylen::localization::FormatterClient::DayPeriod period)> getDayPeriodName;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view formatNumber(std::string_view language, double value, const haylen::localization::FormatterClient::NumberOptions& options) override {
        calls.emplace_back("formatNumber");
        if (answers.formatNumber) {
            return answers.formatNumber(language, value, options);
        }
        return {};
    }

    [[nodiscard]] std::string_view formatDate(std::string_view language, std::int64_t seconds, const haylen::localization::FormatterClient::DateOptions& options) override {
        calls.emplace_back("formatDate");
        if (answers.formatDate) {
            return answers.formatDate(language, seconds, options);
        }
        return {};
    }

    [[nodiscard]] std::string_view formatList(std::string_view language, std::span<const HaylenString> items, haylen::localization::FormatterClient::ListType type) override {
        calls.emplace_back("formatList");
        if (answers.formatList) {
            return answers.formatList(language, items, type);
        }
        return {};
    }

    [[nodiscard]] haylen::localization::FormatterClient::Calendar getCalendar(std::string_view language) override {
        calls.emplace_back("getCalendar");
        if (answers.getCalendar) {
            return answers.getCalendar(language);
        }
        return {};
    }

    [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t month, haylen::localization::FormatterClient::Width width) override {
        calls.emplace_back("getMonthName");
        if (answers.getMonthName) {
            return answers.getMonthName(language, month, width);
        }
        return {};
    }

    [[nodiscard]] std::string_view getDayName(std::string_view language, haylen::localization::FormatterClient::Weekday day, haylen::localization::FormatterClient::Width width) override {
        calls.emplace_back("getDayName");
        if (answers.getDayName) {
            return answers.getDayName(language, day, width);
        }
        return {};
    }

    [[nodiscard]] std::string_view getDayPeriodName(std::string_view language, haylen::localization::FormatterClient::DayPeriod period) override {
        calls.emplace_back("getDayPeriodName");
        if (answers.getDayPeriodName) {
            return answers.getDayPeriodName(language, period);
        }
        return {};
    }
};

} // namespace haylen::test
