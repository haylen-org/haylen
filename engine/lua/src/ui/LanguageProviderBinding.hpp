#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::lua::ui {

// Adds the providers of the language services of code editors that scripts write with `ui.addLanguageProvider`, whose functions answer suggestions, hints, signatures, code actions, formatting and diagnostics for the editors of a language.
class LanguageProviderBinding final {
  public:
    // Adds a provider from `{language, suggest, hover, signature, actions, format, diagnose, cancel, suggestionTriggers, signatureTriggers, owner}` and returns its connection. The provider ends with its owner, or with the default owner without one.
    static int add(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 11> kFields{"language", "suggest", "hover", "signature", "actions", "format", "diagnose", "cancel", "suggestionTriggers", "signatureTriggers", "owner"};

    // The functions of the services, in the order of the services.
    static constexpr std::array<const char*, 6> kServiceFields{"suggest", "hover", "signature", "actions", "format", "diagnose"};
};

} // namespace haylen::lua::ui
