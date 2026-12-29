#pragma once

#include <array>
#include <optional>
#include <string>
#include <string_view>

struct lua_State;

#include "haylen/core/Variant.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/lua/Options.hpp"

namespace haylen::lua::localization {
// Installs `haylen.localization`, which adds languages, follows the languages of the system or the choice of the app and translates keys.
class LocalizationBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 6> kNumberOptions{"style", "minimumFractionDigits", "maximumFractionDigits", "currency", "grouping", "language"};
    static constexpr std::array<std::string_view, 4> kDateOptions{"date", "time", "timeZoneOffset", "language"};
    static constexpr std::array<std::string_view, 2> kListOptions{"type", "language"};
    static constexpr std::array<std::string_view, 2> kPluralOptions{"ordinal", "language"};
    static constexpr std::array<std::string_view, 2> kNameOptions{"width", "language"};
    static constexpr std::array<std::string_view, 1> kLanguageOptions{"language"};
    static constexpr std::array<std::string_view, 1> kOwnerOptions{"owner"};
    static constexpr std::array<const char*, 2> kRuleMethods{"select", "selectOrdinal"};

    // The catalog that the engine chose, whose client answers `unsupported` with its sentence where no plugin provides one.
    [[nodiscard]] static haylen::localization::CatalogsClient getCatalogs(lua_State* L);

    // The formatter of the engine, whose client answers `unsupported` with its sentence where no plugin provides one.
    [[nodiscard]] static haylen::localization::FormatterClient getFormatter(lua_State* L);

    // Reads the arguments of a text at the index, a table of their names or nothing.
    [[nodiscard]] static haylen::core::Variant readArguments(lua_State* L, int index);

    // Reads the `language` option of the table at the index, the current language by default, or English in an app without languages.
    [[nodiscard]] static std::string readLanguage(lua_State* L, const std::optional<lua::Options>& fields);

    // Reads the `width` of names from the option table at the index, which also takes `language`, the long names by default.
    [[nodiscard]] static haylen::localization::FormatterClient::Width readWidth(const std::optional<lua::Options>& fields);

    static int addTexts(lua_State* L);
    static int loadFolder(lua_State* L);
    static int loadFolderAsync(lua_State* L);
    static int setLanguage(lua_State* L);
    static int language(lua_State* L);
    static int followSystem(lua_State* L);
    static int followingSystem(lua_State* L);
    static int setFallback(lua_State* L);
    static int fallback(lua_State* L);
    static int setPseudo(lua_State* L);
    static int pseudo(lua_State* L);
    static int languages(lua_State* L);
    static int has(lua_State* L);
    static int text(lua_State* L);
    static int format(lua_State* L);
    static int findBestMatch(lua_State* L);
    static int normalizeTag(lua_State* L);
    static int direction(lua_State* L);
    static int formatNumber(lua_State* L);
    static int formatDate(lua_State* L);
    static int formatList(lua_State* L);
    static int pluralCategory(lua_State* L);
    static int addPluralRules(lua_State* L);
    static int firstDay(lua_State* L);
    static int dayNames(lua_State* L);
    static int monthNames(lua_State* L);
    static int hourCycle(lua_State* L);
    static int assetPath(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::localization
