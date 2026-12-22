// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `ee7f65f81d74a3fbdf633530f7526ceda614cf8b6f65d52f1004fca4d1459204`.
#pragma once

#include <array>
#include <cstddef>
#include <lua.hpp>
#include <span>

#include "haylen/core/ContractValues.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Stack.hpp"

namespace haylen::lua::localization {

// The client of the service `haylen.localization.Formatter` for scripts, a userdata whose methods call the functions of the object that the C++ layer handed over. The formatter of numbers, dates and lists in a language, with the names and the facts of its calendar, which the runtime of each platform provides from the formatters of its system, so every language that the system knows is written as the system writes it. A plugin of the engine that provides the service replaces the formatter of the platform for that engine. A language that the formatter does not know takes the forms of its base language, or of the root language of the formatter.
class FormatterClientBinding final {
  public:
    static constexpr const char* kMetatable = "haylen.localization.Formatter";

    // The methods of the client, which `lua::ContractClients::install` puts in its metatable.
    [[nodiscard]] static const luaL_Reg* getMethods() noexcept {
        static constexpr std::array<luaL_Reg, 8> methods{{
            {"formatNumber", &formatNumber},
            {"formatDate", &formatDate},
            {"formatList", &formatList},
            {"getCalendar", &getCalendar},
            {"getMonthName", &getMonthName},
            {"getDayName", &getDayName},
            {"getDayPeriodName", &getDayPeriodName},
            {nullptr, nullptr},
        }};
        return methods.data();
    }

  private:
    static int formatNumber(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto value = haylen::lua::Stack::read<double>(L, 3);
            const auto options = readLocalizationFormatterNumberOptions(L, 4, storage);
            const auto result = client.formatNumber(language, value, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int formatDate(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto seconds = haylen::lua::Stack::read<std::int64_t>(L, 3);
            const auto options = readLocalizationFormatterDateOptions(L, 4);
            const auto result = client.formatDate(language, seconds, options);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int formatList(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto items = readStringList(L, 3, storage);
            const auto type = haylen::lua::Stack::read<haylen::localization::FormatterClient::ListType>(L, 4);
            const auto result = client.formatList(language, items, type);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getCalendar(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto result = client.getCalendar(language);
            pushLocalizationFormatterCalendar(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getMonthName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto month = haylen::lua::Stack::read<std::int32_t>(L, 3);
            const auto width = haylen::lua::Stack::read<haylen::localization::FormatterClient::Width>(L, 4);
            const auto result = client.getMonthName(language, month, width);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDayName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto day = haylen::lua::Stack::read<haylen::localization::FormatterClient::Weekday>(L, 3);
            const auto width = haylen::lua::Stack::read<haylen::localization::FormatterClient::Width>(L, 4);
            const auto result = client.getDayName(language, day, width);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static int getDayPeriodName(lua_State* L) {
        // clang-format off
        return haylen::lua::Binding::guarded(L, [L] {
            const haylen::localization::FormatterClient client(haylen::lua::ContractValues::checkObject(L, 1, kMetatable));
            haylen::lua::ContractValues::Storage storage;
            const auto language = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, 2));
            const auto period = haylen::lua::Stack::read<haylen::localization::FormatterClient::DayPeriod>(L, 3);
            const auto result = client.getDayPeriodName(language, period);
            haylen::lua::Stack::push(L, result);
            return 1;
        });
        // clang-format on
    }

    static void pushLocalizationFormatterCalendar(lua_State* L, const haylen::localization::FormatterClient::Calendar& value) {
        lua_createtable(L, 0, 2);
        haylen::lua::Stack::push(L, value.firstDay);
        lua_setfield(L, -2, "firstDay");
        haylen::lua::Stack::push(L, value.hourCycle);
        lua_setfield(L, -2, "hourCycle");
    }

    [[nodiscard]] static haylen::localization::FormatterClient::DateOptions readLocalizationFormatterDateOptions(lua_State* L, int index) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::localization::FormatterClient::DateOptions result;
        lua_getfield(L, table, "parts");
        if (!lua_isnil(L, -1)) {
            result.parts = haylen::lua::Stack::read<haylen::localization::FormatterClient::DateParts>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "date");
        if (!lua_isnil(L, -1)) {
            result.date = haylen::lua::Stack::read<haylen::localization::FormatterClient::DateStyle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "timeZone");
        if (!lua_isnil(L, -1)) {
            result.timeZone = haylen::lua::Stack::read<haylen::localization::FormatterClient::TimeZone>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "offsetMinutes");
        if (!lua_isnil(L, -1)) {
            result.offsetMinutes = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static haylen::localization::FormatterClient::NumberOptions readLocalizationFormatterNumberOptions(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        haylen::localization::FormatterClient::NumberOptions result;
        lua_getfield(L, table, "style");
        if (!lua_isnil(L, -1)) {
            result.style = haylen::lua::Stack::read<haylen::localization::FormatterClient::NumberStyle>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "minimumFractionDigits");
        if (!lua_isnil(L, -1)) {
            result.minimumFractionDigits = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "maximumFractionDigits");
        if (!lua_isnil(L, -1)) {
            result.maximumFractionDigits = haylen::lua::Stack::read<std::int32_t>(L, -1);
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "currency");
        if (!lua_isnil(L, -1)) {
            result.currency = storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1));
        }
        lua_pop(L, 1);
        lua_getfield(L, table, "grouping");
        if (!lua_isnil(L, -1)) {
            result.grouping = haylen::lua::Stack::read<bool>(L, -1);
        }
        lua_pop(L, 1);
        return result;
    }

    [[nodiscard]] static std::span<const HaylenString> readStringList(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        luaL_checktype(L, index, LUA_TTABLE);
        const int table = lua_absindex(L, index);
        const auto count = static_cast<std::size_t>(luaL_len(L, table));
        const std::span<HaylenString> items = storage.makeItems<HaylenString>(count);
        for (std::size_t position = 0; position < count; ++position) {
            lua_rawgeti(L, table, static_cast<lua_Integer>(position + 1));
            items[position] = haylen::core::ContractValues::toC(storage.keepText(haylen::lua::Stack::read<std::string_view>(L, -1)));
            lua_pop(L, 1);
        }
        return items;
    }
};

} // namespace haylen::lua::localization
