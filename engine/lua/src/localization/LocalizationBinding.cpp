#include "localization/LocalizationBinding.hpp"

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <format>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/LoadError.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/localization/FormatterRules.hpp"
#include "haylen/localization/LanguageTag.hpp"
#include "haylen/localization/LocalizationPlugin.hpp"
#include "haylen/localization/PluralRuleClient.hpp"
#include "haylen/localization/PluralRulesClient.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/localization/ScriptedPluralRuleProvider.hpp"
#include "haylen/text/Direction.hpp"
#include "runtime/Owners.hpp"

namespace haylen::lua::localization {

haylen::localization::CatalogsClient LocalizationBinding::getCatalogs(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::localization::CatalogsClient>();
}

// Adds the texts of a language with `addTexts(language, texts[, {owner}])`, and returns the connection that removes them.
int LocalizationBinding::addTexts(lua_State* L) {
    const auto language = lua::Stack::read<std::string_view>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const haylen::core::Variant texts = lua::VariantConverter::read(L, 2, haylen::core::Variant::Kind::Map);
    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kOwnerOptions});
    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, fields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    try {
        getCatalogs(L).addTexts(language, texts, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    lua::Owners::hold(L, holder);
    return 1;
}

int LocalizationBinding::loadFolder(lua_State* L) {
    haylen::core::Engine& owner = lua::Runtime::getEngine(L);
    const auto folder = lua::Stack::read<std::string_view>(L, 1);
    lua::Stack::push(L, owner.getService<haylen::localization::LocalizationPlugin>().loadFolder(folder));
    return 1;
}

// The languages of the folder load whatever happens to the call, so a call that the owner or the cancellation gave up only leaves its promise rejected.
int LocalizationBinding::loadFolderAsync(lua_State* L) {
    haylen::core::Engine& owner = lua::Runtime::getEngine(L);
    const auto folder = lua::Stack::read<std::string_view>(L, 1);
    lua::Promise::checkOptions(L, 2);

    const lua::Promise promise(owner);
    // clang-format off
    owner.getService<haylen::localization::LocalizationPlugin>().loadFolderAsync(folder, [promise](haylen::core::Result<std::vector<std::string>, haylen::assets::LoadError> languages) {
        promise.settle(std::move(languages), [](lua_State* state, const std::vector<std::string>& names) { lua::Stack::push(state, names); });
    });
    // clang-format on
    promise.tie(L, 2, "localization.loadFolderAsync");
    promise.push(L);
    return 1;
}

int LocalizationBinding::setLanguage(lua_State* L) {
    getCatalogs(L).setLanguage(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int LocalizationBinding::language(lua_State* L) {
    lua::Stack::push(L, getCatalogs(L).getLanguage());
    return 1;
}

int LocalizationBinding::followSystem(lua_State* L) {
    getCatalogs(L).followSystem();
    return 0;
}

int LocalizationBinding::followingSystem(lua_State* L) {
    lua::Stack::push(L, getCatalogs(L).isFollowingSystem());
    return 1;
}

int LocalizationBinding::setFallback(lua_State* L) {
    getCatalogs(L).setFallback(lua::Stack::read<std::string_view>(L, 1));
    return 0;
}

int LocalizationBinding::fallback(lua_State* L) {
    lua::Stack::push(L, getCatalogs(L).getFallback());
    return 1;
}

int LocalizationBinding::setPseudo(lua_State* L) {
    getCatalogs(L).setPseudo(lua::Stack::read<bool>(L, 1));
    return 0;
}

int LocalizationBinding::pseudo(lua_State* L) {
    lua::Stack::push(L, getCatalogs(L).isPseudo());
    return 1;
}

int LocalizationBinding::languages(lua_State* L) {
    const haylen::localization::CatalogsClient catalogs = getCatalogs(L);
    const std::uint32_t count = catalogs.getLanguageCount();
    lua_createtable(L, static_cast<int>(count), 0);
    for (std::uint32_t index = 0; index < count; ++index) {
        lua::Stack::push(L, catalogs.getLanguageAt(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

int LocalizationBinding::has(lua_State* L) {
    lua::Stack::push(L, getCatalogs(L).has(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// A list is refused before it is read, since an empty table reads as a map of no arguments.
haylen::core::Variant LocalizationBinding::readArguments(lua_State* L, int index) {
    if (lua_istable(L, index) && lua_rawlen(L, index) > 0) {
        throw std::runtime_error("The arguments of a text are a table of their names, such as {name = 'Ana'}, or nothing.");
    }

    return lua::VariantConverter::read(L, index, haylen::core::Variant::Kind::Map);
}

// Translates with `text(key[, arguments])`, where `arguments` fill `{name}` placeholders and `count` picks the plural form.
int LocalizationBinding::text(lua_State* L) {
    const auto key = lua::Stack::read<std::string_view>(L, 1);
    const haylen::core::Variant arguments = readArguments(L, 2);
    lua::Stack::push(L, getCatalogs(L).getText(key, arguments));
    return 1;
}

// Fills with `format(text[, arguments])` the placeholders of a text that is not a key, the way `text` fills the texts of the catalog.
int LocalizationBinding::format(lua_State* L) {
    const auto pattern = lua::Stack::read<std::string_view>(L, 1);
    const haylen::core::Variant arguments = readArguments(L, 2);
    lua::Stack::push(L, haylen::localization::Catalog::format(pattern, arguments));
    return 1;
}

// Returns with `direction([language])` the direction the current or the named language declares, `leftToRight` or `rightToLeft`.
int LocalizationBinding::direction(lua_State* L) {
    const haylen::localization::CatalogsClient catalogs = getCatalogs(L);
    const std::string language = lua_isnoneornil(L, 1) ? std::string(catalogs.getLanguage()) : lua::Stack::read<std::string>(L, 1);
    const haylen::text::Direction written = catalogs.isRightToLeft(language) ? haylen::text::Direction::RightToLeft : haylen::text::Direction::LeftToRight;
    lua::Stack::push(L, haylen::core::EnumNames<haylen::text::Direction>::name(written));
    return 1;
}

// Returns with `findBestMatch(tag)` the added language closest to the tag, or nil when none is close.
int LocalizationBinding::findBestMatch(lua_State* L) {
    const std::string_view found = getCatalogs(L).findBestMatch(lua::Stack::read<std::string_view>(L, 1));
    if (found.empty()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, found);
    return 1;
}

int LocalizationBinding::normalizeTag(lua_State* L) {
    lua::Stack::push(L, haylen::localization::Catalog::normalizeTag(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

// The option takes a language tag in any form, so its canonical form picks the rules and the marks that the catalog would pick for it.
std::string LocalizationBinding::readLanguage(lua_State* L, const std::optional<lua::Options>& fields) {
    std::optional<std::string> language;
    if (fields) {
        fields->read("language", language);
    }

    return language ? haylen::localization::LanguageTag::normalize(*language) : std::string(haylen::localization::FormatterRules::resolveLanguage(getCatalogs(L).getLanguage()));
}

haylen::localization::FormatterClient LocalizationBinding::getFormatter(lua_State* L) {
    return lua::Runtime::getEngine(L).findClient<haylen::localization::FormatterClient>();
}

// Writes a number with `formatNumber(value[, {style, minimumFractionDigits, maximumFractionDigits, currency, grouping, language}])`.
int LocalizationBinding::formatNumber(lua_State* L) {
    const double value = luaL_checknumber(L, 1);
    std::string currency = "USD";
    std::optional<std::uint32_t> minimum;
    std::optional<std::uint32_t> maximum;
    haylen::localization::FormatterClient::NumberOptions options{.style = haylen::localization::FormatterClient::NumberStyle::Decimal, .grouping = true};
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kNumberOptions});
    if (fields) {
        std::string style;
        fields->read("style", style);
        if (!style.empty()) {
            const std::optional<haylen::localization::FormatterClient::NumberStyle> found = haylen::core::EnumNames<haylen::localization::FormatterClient::NumberStyle>::fromName(style);
            if (!found) {
                throw std::runtime_error("The style of a number must be \"decimal\", \"percent\", \"currency\" or \"compact\".");
            }

            options.style = *found;
        }

        fields->read("minimumFractionDigits", minimum);
        fields->read("maximumFractionDigits", maximum);
        fields->read("currency", currency);
        fields->read("grouping", options.grouping);
    }

    options.hasMinimumFractionDigits = minimum.has_value();
    options.minimumFractionDigits = minimum.value_or(0U);
    options.hasMaximumFractionDigits = maximum.has_value();
    options.maximumFractionDigits = maximum.value_or(0U);
    options.currency = currency;
    lua::Stack::push(L, getFormatter(L).formatNumber(readLanguage(L, fields), value, options));
    return 1;
}

// Writes a moment in Unix seconds with `formatDate(seconds[, {date = 'medium', time = false, timeZoneOffset, language}])`, where `date = false` leaves the date out.
int LocalizationBinding::formatDate(lua_State* L) {
    const double moment = luaL_checknumber(L, 1);
    if (!(moment >= -0x1p63 && moment < 0x1p63)) {
        throw std::invalid_argument("A moment to format is a finite number of seconds within the range of 64-bit integers.");
    }

    bool date = true;
    bool time = false;
    std::optional<std::int32_t> offset;
    haylen::localization::FormatterClient::DateOptions options{.date = haylen::localization::FormatterClient::DateStyle::Medium};
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kDateOptions});
    if (fields) {
        if (lua_getfield(L, 2, "date") == LUA_TBOOLEAN && lua_toboolean(L, -1) == 0) {
            date = false;
        } else if (!lua_isnil(L, -1)) {
            const std::optional<haylen::localization::FormatterClient::DateStyle> found = lua_type(L, -1) == LUA_TSTRING ? haylen::core::EnumNames<haylen::localization::FormatterClient::DateStyle>::fromName(lua_tostring(L, -1)) : std::nullopt;
            if (!found) {
                throw std::runtime_error("The date of a date format must be \"short\", \"medium\", \"long\", \"full\", \"month\" or false.");
            }

            options.date = *found;
        }

        lua_pop(L, 1);
        fields->read("time", time);
        fields->read("timeZoneOffset", offset);
    }

    if (!date && !time) {
        throw std::runtime_error("A date format writes the date, the time or both. Give \"date\" a style or set \"time\" to true.");
    }

    options.parts = !date ? haylen::localization::FormatterClient::DateParts::Time : time ? haylen::localization::FormatterClient::DateParts::DateAndTime : haylen::localization::FormatterClient::DateParts::Date;
    options.timeZone = offset ? haylen::localization::FormatterClient::TimeZone::Offset : haylen::localization::FormatterClient::TimeZone::Device;
    options.offsetMinutes = offset.value_or(0);
    lua::Stack::push(L, getFormatter(L).formatDate(readLanguage(L, fields), static_cast<std::int64_t>(moment), options));
    return 1;
}

// Joins strings with `formatList(items[, {type = 'and', language}])`.
int LocalizationBinding::formatList(lua_State* L) {
    const std::vector<std::string> items = lua::Stack::read<std::vector<std::string>>(L, 1);
    haylen::localization::FormatterClient::ListType type = haylen::localization::FormatterClient::ListType::And;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kListOptions});
    if (fields) {
        std::string name;
        fields->read("type", name);
        if (!name.empty()) {
            const std::optional<haylen::localization::FormatterClient::ListType> found = haylen::core::EnumNames<haylen::localization::FormatterClient::ListType>::fromName(name);
            if (!found) {
                throw std::runtime_error("The type of a list must be \"and\" or \"or\".");
            }

            type = *found;
        }
    }

    std::vector<HaylenString> texts;
    texts.reserve(items.size());
    for (const std::string& item : items) {
        texts.push_back(haylen::core::ContractValues::toC(item));
    }

    lua::Stack::push(L, getFormatter(L).formatList(readLanguage(L, fields), texts, type));
    return 1;
}

haylen::localization::FormatterClient::Width LocalizationBinding::readWidth(const std::optional<lua::Options>& fields) {
    haylen::localization::FormatterClient::Width width = haylen::localization::FormatterClient::Width::Long;
    if (fields) {
        fields->read("width", width);
    }

    return width;
}

// Returns the day that starts the weeks of a language with `firstDay([{language}])`, such as `monday`.
int LocalizationBinding::firstDay(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kLanguageOptions});
    lua::Stack::push(L, getFormatter(L).getCalendar(readLanguage(L, fields)).firstDay);
    return 1;
}

// Returns the names of the days from Sunday with `dayNames([{width = 'long', language}])`.
int LocalizationBinding::dayNames(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kNameOptions});
    const haylen::localization::FormatterClient::Width width = readWidth(fields);
    const std::string language = readLanguage(L, fields);
    const haylen::localization::FormatterClient formatter = getFormatter(L);
    lua_createtable(L, 7, 0);
    for (int day = 0; day < 7; ++day) {
        lua::Stack::push(L, formatter.getDayName(language, static_cast<haylen::localization::FormatterClient::Weekday>(day), width));
        lua_rawseti(L, -2, day + 1);
    }

    return 1;
}

// Returns the names of the months from January with `monthNames([{width = 'long', language}])`.
int LocalizationBinding::monthNames(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kNameOptions});
    const haylen::localization::FormatterClient::Width width = readWidth(fields);
    const std::string language = readLanguage(L, fields);
    const haylen::localization::FormatterClient formatter = getFormatter(L);
    lua_createtable(L, 12, 0);
    for (int month = 1; month <= 12; ++month) {
        lua::Stack::push(L, formatter.getMonthName(language, month, width));
        lua_rawseti(L, -2, month);
    }

    return 1;
}

// Returns whether the clock of a language counts twelve or twenty-four hours with `hourCycle([{language}])`, as `h12` or `h23`.
int LocalizationBinding::hourCycle(lua_State* L) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kLanguageOptions});
    lua::Stack::push(L, getFormatter(L).getCalendar(readLanguage(L, fields)).hourCycle);
    return 1;
}

// Returns the plural category of a count with `pluralCategory(count[, {ordinal = false, language}])`.
int LocalizationBinding::pluralCategory(lua_State* L) {
    const double count = luaL_checknumber(L, 1);
    bool ordinal = false;
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kPluralOptions});
    if (fields) {
        fields->read("ordinal", ordinal);
    }

    const std::string language = readLanguage(L, fields);
    const haylen::localization::CatalogsClient catalogs = getCatalogs(L);
    const haylen::localization::PluralRuleClient::Category category = ordinal ? catalogs.selectOrdinal(language, count) : catalogs.selectPlural(language, count);
    lua::Stack::push(L, category);
    return 1;
}

// Adds the plural rules of a language with `addPluralRules(language, rules[, {owner}])`, whose methods `select(count)` and `selectOrdinal(count)` return a plural category, and returns the connection that removes them.
int LocalizationBinding::addPluralRules(lua_State* L) {
    const auto language = lua::Stack::read<std::string_view>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    for (const char* method : kRuleMethods) {
        const int type = lua_getfield(L, 2, method);
        lua_pop(L, 1);
        if (type != LUA_TFUNCTION) {
            throw std::runtime_error(std::format("The plural rules need the method \"{}\", which returns the plural category of a count, such as \"one\" or \"other\".", method));
        }
    }

    const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kOwnerOptions});
    HaylenOwner owner = 0;
    const int holder = lua::Owners::pushOwner(L, fields);
    haylen::core::Connection connection = lua::ContractValues::makeOwner(L, holder, owner);
    auto rules = std::make_unique<ScriptedPluralRuleProvider>();
    rules->bindTable(lua::Reference(L, 2));
    const haylen::localization::PluralRuleClient object(rules->getProvidedObject());

    lua::ContractValues::Storage storage;
    storage.keepProvider(std::move(rules));
    storage.keepUntilEnd(L, owner);
    try {
        lua::Runtime::getEngine(L).getClient<haylen::localization::PluralRulesClient>().add(language, object, owner);
    } catch (...) {
        connection.disconnect();
        throw;
    }

    lua::Userdata::emplace<haylen::core::Connection>(L, std::move(connection));
    lua::Owners::hold(L, holder);
    return 1;
}

int LocalizationBinding::assetPath(lua_State* L) {
    lua::Stack::push(L, getCatalogs(L).getAssetPath(lua::Stack::read<std::string_view>(L, 1)));
    return 1;
}

int LocalizationBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"addTexts", &lua::Binding::native<&addTexts>}, {"loadFolder", &lua::Binding::native<&loadFolder>}, {"loadFolderAsync", &lua::Binding::native<&loadFolderAsync>}, {"setLanguage", &lua::Binding::native<&setLanguage>}, {"language", &lua::Binding::native<&language>}, {"followSystem", &lua::Binding::native<&followSystem>}, {"followingSystem", &lua::Binding::native<&followingSystem>}, {"setFallback", &lua::Binding::native<&setFallback>}, {"fallback", &lua::Binding::native<&fallback>}, {"setPseudo", &lua::Binding::native<&setPseudo>}, {"pseudo", &lua::Binding::native<&pseudo>}, {"languages", &lua::Binding::native<&languages>}, {"has", &lua::Binding::native<&has>}, {"text", &lua::Binding::native<&text>}, {"format", &lua::Binding::native<&format>}, {"findBestMatch", &lua::Binding::native<&findBestMatch>}, {"normalizeTag", &lua::Binding::native<&normalizeTag>}, {"direction", &lua::Binding::native<&direction>}, {"formatNumber", &lua::Binding::native<&formatNumber>}, {"formatDate", &lua::Binding::native<&formatDate>}, {"formatList", &lua::Binding::native<&formatList>}, {"pluralCategory", &lua::Binding::native<&pluralCategory>}, {"addPluralRules", &lua::Binding::native<&addPluralRules>}, {"firstDay", &lua::Binding::native<&firstDay>}, {"dayNames", &lua::Binding::native<&dayNames>}, {"monthNames", &lua::Binding::native<&monthNames>}, {"hourCycle", &lua::Binding::native<&hourCycle>}, {"assetPath", &lua::Binding::native<&assetPath>}, {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void LocalizationBinding::install(lua_State* L) {
    lua::Binding::preload(L, "haylen.localization", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::localization
