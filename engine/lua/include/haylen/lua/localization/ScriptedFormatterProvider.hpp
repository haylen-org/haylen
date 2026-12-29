// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `4a054a6a1c0c06e5ff6ce380d3f2093f5f549295a5536ffad9f5f2246957110e`.
#pragma once

#include <cstddef>
#include <lua.hpp>
#include <span>
#include <string>
#include <string_view>

#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/localization/FormatterProvider.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The provider of the service `haylen.localization.Formatter` that a Lua table gives, calling the method of the table with the name of each function. The formatter of numbers, dates and lists in a language, with the names and the facts of its calendar, which the runtime of each platform provides from the formatters of its system, so every language that the system knows is written as the system writes it. A plugin of the engine that provides the service replaces the formatter of the platform for that engine. A language that the formatter does not know takes the forms of its base language, or of the root language of the formatter.
class ScriptedFormatterProvider final : public haylen::localization::FormatterProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedFormatterProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.localization.Formatter";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] HaylenObject* findProvidedInner() noexcept override {
        return &getInnerObject();
    }

    [[nodiscard]] std::string findMissing(lua_State* L, int index) const override {
        return nameMissing(L, index, {"formatNumber", "formatDate", "formatList", "getCalendar", "getMonthName", "getDayName", "getDayPeriodName"});
    }

    [[nodiscard]] std::string_view formatNumber(std::string_view language, double value, const haylen::localization::FormatterClient::NumberOptions& options) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("formatNumber", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, value);
            pushLocalizationFormatterNumberOptions(L, options);
            callMethod(L, 3, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view formatDate(std::string_view language, std::int64_t seconds, const haylen::localization::FormatterClient::DateOptions& options) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("formatDate", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, seconds);
            pushLocalizationFormatterDateOptions(L, options);
            callMethod(L, 3, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view formatList(std::string_view language, std::span<const HaylenString> items, haylen::localization::FormatterClient::ListType type) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("formatList", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            pushStringList(L, items);
            haylen::lua::Stack::push(L, type);
            callMethod(L, 3, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] haylen::localization::FormatterClient::Calendar getCalendar(std::string_view language) override {
        haylen::localization::FormatterClient::Calendar result{};
        // clang-format off
        runMethod("getCalendar", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            callMethod(L, 1, 1);
            result = readLocalizationFormatterCalendar(L, -1);
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getMonthName(std::string_view language, std::int32_t month, haylen::localization::FormatterClient::Width width) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getMonthName", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, month);
            haylen::lua::Stack::push(L, width);
            callMethod(L, 3, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getDayName(std::string_view language, haylen::localization::FormatterClient::Weekday day, haylen::localization::FormatterClient::Width width) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getDayName", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, day);
            haylen::lua::Stack::push(L, width);
            callMethod(L, 3, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

    [[nodiscard]] std::string_view getDayPeriodName(std::string_view language, haylen::localization::FormatterClient::DayPeriod period) override {
        results.clear();
        std::string_view result{};
        // clang-format off
        runMethod("getDayPeriodName", [&](lua_State* L) {
            haylen::lua::Stack::push(L, language);
            haylen::lua::Stack::push(L, period);
            callMethod(L, 2, 1);
            result = results.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        });
        // clang-format on
        return result;
    }

  private:
    static void pushLocalizationFormatterDateOptions(lua_State* L, const haylen::localization::FormatterClient::DateOptions& value) {
        lua_createtable(L, 0, 4);
        haylen::lua::Stack::push(L, value.parts);
        lua_setfield(L, -2, "parts");
        haylen::lua::Stack::push(L, value.date);
        lua_setfield(L, -2, "date");
        haylen::lua::Stack::push(L, value.timeZone);
        lua_setfield(L, -2, "timeZone");
        haylen::lua::Stack::push(L, value.offsetMinutes);
        lua_setfield(L, -2, "offsetMinutes");
    }

    static void pushLocalizationFormatterNumberOptions(lua_State* L, const haylen::localization::FormatterClient::NumberOptions& value) {
        lua_createtable(L, 0, 7);
        haylen::lua::Stack::push(L, value.style);
        lua_setfield(L, -2, "style");
        haylen::lua::Stack::push(L, value.hasMinimumFractionDigits);
        lua_setfield(L, -2, "hasMinimumFractionDigits");
        haylen::lua::Stack::push(L, value.minimumFractionDigits);
        lua_setfield(L, -2, "minimumFractionDigits");
        haylen::lua::Stack::push(L, value.hasMaximumFractionDigits);
        lua_setfield(L, -2, "hasMaximumFractionDigits");
        haylen::lua::Stack::push(L, value.maximumFractionDigits);
        lua_setfield(L, -2, "maximumFractionDigits");
        haylen::lua::Stack::push(L, value.currency);
        lua_setfield(L, -2, "currency");
        haylen::lua::Stack::push(L, value.grouping);
        lua_setfield(L, -2, "grouping");
    }

    static void pushStringList(lua_State* L, std::span<const HaylenString> items) {
        lua_createtable(L, static_cast<int>(items.size()), 0);
        for (std::size_t position = 0; position < items.size(); ++position) {
            haylen::lua::Stack::push(L, haylen::core::ContractValues::fromC(items[position]));
            lua_rawseti(L, -2, static_cast<lua_Integer>(position + 1));
        }
    }

    [[nodiscard]] static haylen::localization::FormatterClient::Calendar readLocalizationFormatterCalendar(lua_State* L, int index) {
        haylen::lua::ValueCheck::requireType(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::localization::FormatterClient::Calendar result;
        haylen::lua::ContractValues::readField(L, table, "firstDay", [&] { result.firstDay = haylen::lua::Stack::read<haylen::localization::FormatterClient::Weekday>(L, -1); });
        haylen::lua::ContractValues::readField(L, table, "hourCycle", [&] { result.hourCycle = haylen::lua::Stack::read<haylen::localization::FormatterClient::HourCycle>(L, -1); });
        return result;
    }

    haylen::lua::ContractValues::Storage results;
};

} // namespace haylen::lua::localization
