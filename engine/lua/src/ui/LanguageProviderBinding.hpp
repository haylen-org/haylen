#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::lua::ui {

// Adds the providers of the language services of code editors that scripts write with `ui.addLanguageProvider`, through the registry `haylen.ui.LanguageProviders` of the plugin contract, whose methods answer suggestions, hints, signatures, code actions, formatting and diagnostics for the editors of a language.
class LanguageProviderBinding final {
  public:
    // Adds the table `{language, suggest, hover, signature, findActions, format, diagnose, cancel, suggestionTriggers, signatureTriggers, owner}` as a provider and returns its connection. The provider ends with its owner, or with the default owner without one.
    static int add(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFields{"language", "suggest", "hover", "signature", "findActions", "format", "diagnose", "cancel", "suggestionTriggers", "signatureTriggers", "owner"};

    // The methods of the services, in the order of the services.
    static constexpr std::array<const char*, 6> kServiceMethods{"suggest", "hover", "signature", "findActions", "format", "diagnose"};

    // Returns whether the table at the index holds the method, and raises an error for a value that is no function.
    [[nodiscard]] static bool hasMethod(lua_State* L, int index, const char* name);
};

} // namespace haylen::lua::ui
